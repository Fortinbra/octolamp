/*
 * This file is part of the MicroPython project, http://micropython.org/
 *
 * The MIT License (MIT)
 *
 * Copyright (c) 2018-2019 Damien P. George
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "dhcpserver.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cyw43_configport.h"
#include "lwip/udp.h"

#define OCTOLAMP_DHCPDISCOVER 1
#define OCTOLAMP_DHCPOFFER 2
#define OCTOLAMP_DHCPREQUEST 3
#define OCTOLAMP_DHCPACK 5

#define OCTOLAMP_DHCP_OPT_SUBNET_MASK 1
#define OCTOLAMP_DHCP_OPT_ROUTER 3
#define OCTOLAMP_DHCP_OPT_DNS 6
#define OCTOLAMP_DHCP_OPT_REQUESTED_IP 50
#define OCTOLAMP_DHCP_OPT_IP_LEASE_TIME 51
#define OCTOLAMP_DHCP_OPT_MSG_TYPE 53
#define OCTOLAMP_DHCP_OPT_SERVER_ID 54
#define OCTOLAMP_DHCP_OPT_END 255

#define OCTOLAMP_DHCP_SERVER_PORT 67
#define OCTOLAMP_DHCP_CLIENT_PORT 68
#define OCTOLAMP_DHCP_DEFAULT_LEASE_TIME_S (24u * 60u * 60u)
#define OCTOLAMP_DHCP_MAC_LENGTH 6

typedef struct
{
    uint8_t op;
    uint8_t htype;
    uint8_t hlen;
    uint8_t hops;
    uint32_t xid;
    uint16_t secs;
    uint16_t flags;
    uint8_t ciaddr[4];
    uint8_t yiaddr[4];
    uint8_t siaddr[4];
    uint8_t giaddr[4];
    uint8_t chaddr[16];
    uint8_t sname[64];
    uint8_t file[128];
    uint8_t options[312];
} dhcp_message_t;

static int dhcp_socket_new_dgram(struct udp_pcb **udp, void *callback_data, udp_recv_fn callback)
{
    *udp = udp_new();

    if (*udp == NULL)
    {
        return -ENOMEM;
    }

    udp_recv(*udp, callback, callback_data);
    return 0;
}

static void dhcp_socket_free(struct udp_pcb **udp)
{
    if (*udp != NULL)
    {
        udp_remove(*udp);
        *udp = NULL;
    }
}

static int dhcp_socket_bind(struct udp_pcb **udp, uint16_t port)
{
    return udp_bind(*udp, IP_ANY_TYPE, port);
}

static int dhcp_socket_sendto(struct udp_pcb **udp, struct netif *network_interface, const void *buffer, size_t length, uint32_t ip, uint16_t port)
{
    if (length > UINT16_MAX)
    {
        length = UINT16_MAX;
    }

    struct pbuf *const packet = pbuf_alloc(PBUF_TRANSPORT, (u16_t)length, PBUF_RAM);

    if (packet == NULL)
    {
        return -ENOMEM;
    }

    memcpy(packet->payload, buffer, length);

    ip_addr_t destination;
    IP4_ADDR(ip_2_ip4(&destination), ip >> 24u & 0xffu, ip >> 16u & 0xffu, ip >> 8u & 0xffu, ip & 0xffu);

    err_t err;

    if (network_interface != NULL)
    {
        err = udp_sendto_if(*udp, packet, &destination, port, network_interface);
    }
    else
    {
        err = udp_sendto(*udp, packet, &destination, port);
    }

    pbuf_free(packet);
    return err == ERR_OK ? (int)length : err;
}

static uint8_t *dhcp_option_find(uint8_t *options, uint8_t command)
{
    for (int index = 0; (index < 308) && (options[index] != OCTOLAMP_DHCP_OPT_END);)
    {
        if (options[index] == command)
        {
            return &options[index];
        }

        index += 2 + options[index + 1];
    }

    return NULL;
}

static void dhcp_option_write_bytes(uint8_t **options, uint8_t command, size_t count, const void *data)
{
    uint8_t *cursor = *options;
    *cursor++ = command;
    *cursor++ = (uint8_t)count;
    memcpy(cursor, data, count);
    *options = cursor + count;
}

static void dhcp_option_write_u8(uint8_t **options, uint8_t command, uint8_t value)
{
    uint8_t *cursor = *options;
    *cursor++ = command;
    *cursor++ = 1u;
    *cursor++ = value;
    *options = cursor;
}

static void dhcp_option_write_u32(uint8_t **options, uint8_t command, uint32_t value)
{
    uint8_t *cursor = *options;
    *cursor++ = command;
    *cursor++ = 4u;
    *cursor++ = (uint8_t)(value >> 24u);
    *cursor++ = (uint8_t)(value >> 16u);
    *cursor++ = (uint8_t)(value >> 8u);
    *cursor++ = (uint8_t)value;
    *options = cursor;
}

static void dhcp_server_process(void *arg, struct udp_pcb *udp, struct pbuf *packet, const ip_addr_t *source_address, u16_t source_port)
{
    dhcp_server_t *const server = arg;
    (void)udp;
    (void)source_address;
    (void)source_port;

    dhcp_message_t message;
    const size_t minimum_size = 243u;

    if (packet->tot_len < minimum_size)
    {
        goto cleanup;
    }

    const size_t length = pbuf_copy_partial(packet, &message, sizeof(message), 0);

    if (length < minimum_size)
    {
        goto cleanup;
    }

    message.op = OCTOLAMP_DHCPOFFER;
    memcpy(&message.yiaddr, &ip4_addr_get_u32(ip_2_ip4(&server->ip)), 4u);

    uint8_t *options = (uint8_t *)&message.options;
    options += 4u;

    uint8_t *const message_type = dhcp_option_find(options, OCTOLAMP_DHCP_OPT_MSG_TYPE);

    if (message_type == NULL)
    {
        goto cleanup;
    }

    switch (message_type[2])
    {
    case OCTOLAMP_DHCPDISCOVER:
    {
        printf(
            "Connectivity DHCP discover: MAC=%02x:%02x:%02x:%02x:%02x:%02x\n",
            message.chaddr[0],
            message.chaddr[1],
            message.chaddr[2],
            message.chaddr[3],
            message.chaddr[4],
            message.chaddr[5]
        );
        int lease_index = DHCPS_MAX_IP;

        for (int index = 0; index < DHCPS_MAX_IP; ++index)
        {
            if (memcmp(server->lease[index].mac, message.chaddr, OCTOLAMP_DHCP_MAC_LENGTH) == 0)
            {
                lease_index = index;
                break;
            }

            if (lease_index == DHCPS_MAX_IP)
            {
                if (memcmp(server->lease[index].mac, "\x00\x00\x00\x00\x00\x00", OCTOLAMP_DHCP_MAC_LENGTH) == 0)
                {
                    lease_index = index;
                }

                const uint32_t expiry = ((uint32_t)server->lease[index].expiry << 16u) | 0xffffu;

                if ((int32_t)(expiry - cyw43_hal_ticks_ms()) < 0)
                {
                    memset(server->lease[index].mac, 0, OCTOLAMP_DHCP_MAC_LENGTH);
                    lease_index = index;
                }
            }
        }

        if (lease_index == DHCPS_MAX_IP)
        {
            goto cleanup;
        }

        message.yiaddr[3] = (uint8_t)(DHCPS_BASE_IP + lease_index);
        dhcp_option_write_u8(&options, OCTOLAMP_DHCP_OPT_MSG_TYPE, OCTOLAMP_DHCPOFFER);
        break;
    }
    case OCTOLAMP_DHCPREQUEST:
    {
        uint8_t *const requested_ip = dhcp_option_find(options, OCTOLAMP_DHCP_OPT_REQUESTED_IP);

        if ((requested_ip == NULL) || (memcmp(requested_ip + 2, &ip4_addr_get_u32(ip_2_ip4(&server->ip)), 3u) != 0))
        {
            goto cleanup;
        }

        const uint8_t lease_index = (uint8_t)(requested_ip[5] - DHCPS_BASE_IP);

        if (lease_index >= DHCPS_MAX_IP)
        {
            goto cleanup;
        }

        if (memcmp(server->lease[lease_index].mac, message.chaddr, OCTOLAMP_DHCP_MAC_LENGTH) != 0)
        {
            if (memcmp(server->lease[lease_index].mac, "\x00\x00\x00\x00\x00\x00", OCTOLAMP_DHCP_MAC_LENGTH) != 0)
            {
                goto cleanup;
            }

            memcpy(server->lease[lease_index].mac, message.chaddr, OCTOLAMP_DHCP_MAC_LENGTH);
        }

        server->lease[lease_index].expiry =
            (uint16_t)((cyw43_hal_ticks_ms() + (OCTOLAMP_DHCP_DEFAULT_LEASE_TIME_S * 1000u)) >> 16u);
        message.yiaddr[3] = (uint8_t)(DHCPS_BASE_IP + lease_index);
        dhcp_option_write_u8(&options, OCTOLAMP_DHCP_OPT_MSG_TYPE, OCTOLAMP_DHCPACK);
        printf(
            "Connectivity DHCP lease: MAC=%02x:%02x:%02x:%02x:%02x:%02x IP=%u.%u.%u.%u\n",
            message.chaddr[0],
            message.chaddr[1],
            message.chaddr[2],
            message.chaddr[3],
            message.chaddr[4],
            message.chaddr[5],
            message.yiaddr[0],
            message.yiaddr[1],
            message.yiaddr[2],
            message.yiaddr[3]
        );
        break;
    }
    default:
        goto cleanup;
    }

    dhcp_option_write_bytes(&options, OCTOLAMP_DHCP_OPT_SERVER_ID, 4u, &ip4_addr_get_u32(ip_2_ip4(&server->ip)));
    dhcp_option_write_bytes(&options, OCTOLAMP_DHCP_OPT_SUBNET_MASK, 4u, &ip4_addr_get_u32(ip_2_ip4(&server->netmask)));
    dhcp_option_write_bytes(&options, OCTOLAMP_DHCP_OPT_ROUTER, 4u, &ip4_addr_get_u32(ip_2_ip4(&server->ip)));
    dhcp_option_write_bytes(&options, OCTOLAMP_DHCP_OPT_DNS, 4u, &ip4_addr_get_u32(ip_2_ip4(&server->ip)));
    dhcp_option_write_u32(&options, OCTOLAMP_DHCP_OPT_IP_LEASE_TIME, OCTOLAMP_DHCP_DEFAULT_LEASE_TIME_S);
    *options++ = OCTOLAMP_DHCP_OPT_END;

    dhcp_socket_sendto(
        &server->udp,
        ip_current_input_netif(),
        &message,
        (size_t)(options - (uint8_t *)&message),
        0xffffffffu,
        OCTOLAMP_DHCP_CLIENT_PORT
    );

cleanup:
    pbuf_free(packet);
}

bool dhcp_server_init(dhcp_server_t *server, const ip_addr_t *ip, const ip_addr_t *netmask)
{
    ip_addr_copy(server->ip, *ip);
    ip_addr_copy(server->netmask, *netmask);
    memset(server->lease, 0, sizeof(server->lease));

    if (dhcp_socket_new_dgram(&server->udp, server, dhcp_server_process) != 0)
    {
        printf("DHCP server startup failed.\n");
        return false;
    }

    if (dhcp_socket_bind(&server->udp, OCTOLAMP_DHCP_SERVER_PORT) != ERR_OK)
    {
        printf("DHCP server bind failed.\n");
        dhcp_socket_free(&server->udp);
        return false;
    }

    printf("Connectivity DHCP server listening on port %u.\n", (unsigned)OCTOLAMP_DHCP_SERVER_PORT);
    return true;
}

void dhcp_server_deinit(dhcp_server_t *server)
{
    dhcp_socket_free(&server->udp);
}

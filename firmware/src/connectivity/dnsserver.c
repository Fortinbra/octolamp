/**
 * Copyright (c) 2022 Raspberry Pi (Trading) Ltd.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "dnsserver.h"

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lwip/ip_addr.h"
#include "lwip/udp.h"

#define OCTOLAMP_DNS_PORT 53
#define OCTOLAMP_DNS_MAX_MESSAGE_SIZE 300
#define OCTOLAMP_DNS_ANSWER_RECORD_LENGTH 16u

typedef struct dns_header_t_
{
    uint16_t id;
    uint16_t flags;
    uint16_t question_count;
    uint16_t answer_record_count;
    uint16_t authority_record_count;
    uint16_t additional_record_count;
} dns_header_t;

static int dns_socket_new_dgram(struct udp_pcb **udp, void *callback_data, udp_recv_fn callback)
{
    *udp = udp_new();

    if (*udp == NULL)
    {
        return -ENOMEM;
    }

    udp_recv(*udp, callback, callback_data);
    return ERR_OK;
}

static void dns_socket_free(struct udp_pcb **udp)
{
    if (*udp != NULL)
    {
        udp_remove(*udp);
        *udp = NULL;
    }
}

static int dns_socket_bind(struct udp_pcb **udp, uint32_t ip, uint16_t port)
{
    ip_addr_t addr;
    IP4_ADDR(&addr, ip >> 24u & 0xffu, ip >> 16u & 0xffu, ip >> 8u & 0xffu, ip & 0xffu);

    const err_t err = udp_bind(*udp, &addr, port);

    if (err != ERR_OK)
    {
        printf("DNS bind failed on port %u: %d\n", port, err);
    }

    return err;
}

static int dns_socket_sendto(struct udp_pcb **udp, const void *buffer, size_t length, const ip_addr_t *destination, uint16_t port)
{
    if (length > UINT16_MAX)
    {
        length = UINT16_MAX;
    }

    struct pbuf *const packet = pbuf_alloc(PBUF_TRANSPORT, (u16_t)length, PBUF_RAM);

    if (packet == NULL)
    {
        printf("DNS response allocation failed.\n");
        return -ENOMEM;
    }

    memcpy(packet->payload, buffer, length);

    const err_t err = udp_sendto(*udp, packet, destination, port);
    pbuf_free(packet);

    if (err != ERR_OK)
    {
        printf("DNS send failed: %d\n", err);
        return err;
    }

    return (int)length;
}

static void dns_server_process(void *arg, struct udp_pcb *udp, struct pbuf *packet, const ip_addr_t *source_address, u16_t source_port)
{
    dns_server_t *const server = arg;
    (void)udp;

    uint8_t message[OCTOLAMP_DNS_MAX_MESSAGE_SIZE];
    dns_header_t *const header = (dns_header_t *)message;

    const size_t message_length = pbuf_copy_partial(packet, message, sizeof(message), 0);

    if (message_length < sizeof(dns_header_t))
    {
        goto cleanup;
    }

    const uint16_t flags = lwip_ntohs(header->flags);
    const uint16_t question_count = lwip_ntohs(header->question_count);

    if ((((flags >> 15u) & 0x1u) != 0u) || (((flags >> 11u) & 0x0fu) != 0u) || (question_count < 1u))
    {
        goto cleanup;
    }

    const uint8_t *const question_start = message + sizeof(dns_header_t);
    const uint8_t *const question_end = message + message_length;
    const uint8_t *question = question_start;

    while (question < question_end)
    {
        if (*question == 0u)
        {
            ++question;
            break;
        }

        const uint8_t label_length = *question++;

        if (label_length > 63u)
        {
            goto cleanup;
        }

        question += label_length;
    }

    if (((size_t)(question - question_start) > 255u) || ((question + 4) > question_end))
    {
        goto cleanup;
    }

    char source_ip_str[16] = "unknown";
    if (IP_IS_V4(source_address))
    {
        ip4addr_ntoa_r(ip_2_ip4(source_address), source_ip_str, sizeof(source_ip_str));
    }

    printf(
        "Connectivity DNS query from %s:%u (%u bytes)\n",
        source_ip_str,
        (unsigned)source_port,
        (unsigned)message_length
    );

    uint8_t *answer = message + (question - message) + 4;
    if (((size_t)(answer - message) + OCTOLAMP_DNS_ANSWER_RECORD_LENGTH) > sizeof(message))
    {
        goto cleanup;
    }

    *answer++ = 0xc0u;
    *answer++ = (uint8_t)(question_start - message);
    *answer++ = 0u;
    *answer++ = 1u;
    *answer++ = 0u;
    *answer++ = 1u;
    *answer++ = 0u;
    *answer++ = 0u;
    *answer++ = 0u;
    *answer++ = 60u;
    *answer++ = 0u;
    *answer++ = 4u;
    memcpy(answer, &server->ip.addr, 4u);
    answer += 4;

    header->flags = lwip_htons((uint16_t)((0x1u << 15u) | (0x1u << 10u) | (0x1u << 7u)));
    header->question_count = lwip_htons(1u);
    header->answer_record_count = lwip_htons(1u);
    header->authority_record_count = 0u;
    header->additional_record_count = 0u;

    dns_socket_sendto(&server->udp, message, (size_t)(answer - message), source_address, source_port);

cleanup:
    pbuf_free(packet);
}

bool dns_server_init(dns_server_t *server, const ip_addr_t *ip)
{
    if (dns_socket_new_dgram(&server->udp, server, dns_server_process) != ERR_OK)
    {
        printf("DNS server startup failed.\n");
        return false;
    }

    if (dns_socket_bind(&server->udp, 0u, OCTOLAMP_DNS_PORT) != ERR_OK)
    {
        printf("DNS server bind failed.\n");
        dns_socket_free(&server->udp);
        return false;
    }

    printf("Connectivity DNS server listening on port %u.\n", (unsigned)OCTOLAMP_DNS_PORT);
    ip_addr_copy(server->ip, *ip);
    return true;
}

void dns_server_deinit(dns_server_t *server)
{
    dns_socket_free(&server->udp);
}

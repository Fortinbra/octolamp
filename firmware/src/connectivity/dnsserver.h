/**
 * Copyright (c) 2022 Raspberry Pi (Trading) Ltd.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef OCTOLAMP_DNSSERVER_H
#define OCTOLAMP_DNSSERVER_H

#include <stdbool.h>
#include <stdint.h>

#include "lwip/ip_addr.h"

typedef struct dns_server_t_
{
    struct udp_pcb *udp;
    ip_addr_t ip;
} dns_server_t;

bool dns_server_init(dns_server_t *server, const ip_addr_t *ip);
void dns_server_deinit(dns_server_t *server);

#endif

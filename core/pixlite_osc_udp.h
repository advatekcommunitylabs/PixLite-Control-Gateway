/* SPDX-License-Identifier: MIT */
#pragma once

#include "pixlite_input.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int socket_fd;
    uint32_t address;
    uint16_t port;
    unsigned generation;
} pg_osc_udp_t;

#define PG_OSC_UDP_INITIALIZER { -1, 0, 0, 0 }

/* IPv4 addresses are in network byte order. The adapter owns this socket on
 * one task and supplies the active interface address and configuration epoch. */
bool pg_osc_udp_sync(pg_osc_udp_t *listener, uint32_t address, uint16_t port, unsigned generation);

/* Returns a packet length, zero for no data, or -1 for a dropped datagram. */
int pg_osc_udp_read(const pg_osc_udp_t *listener, uint32_t sender, uint8_t packet[PG_OSC_MAX_PACKET + 1]);

#ifdef __cplusplus
}
#endif

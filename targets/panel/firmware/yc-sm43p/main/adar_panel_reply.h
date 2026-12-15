#pragma once

#include "adar_wire.h"

typedef struct {
    uint32_t family;
    uint32_t oem;
    uint8_t firmware_check_bit;
    bool a4s_compatibility;
} adar_panel_identity_t;

typedef struct {
    uint8_t mac[ADAR_MAC_BYTES];
    /* IPv4 addresses in host byte order. */
    uint32_t address;
    uint32_t netmask;
    uint32_t gateway;
    const char *version;
    const char *nickname;
    bool automatic_ip;
    bool web_ready;
} adar_panel_interface_t;

bool adar_panel_identity_valid(const adar_panel_identity_t *identity);

/* Zero means no response. A successful response preserves the ingress broadcast
 * destination or uses the client multicast group. The caller keeps the source port. */
size_t adar_panel_reply(const adar_panel_identity_t *identity, const adar_panel_interface_t *interface,
                       uint32_t received_on, const uint8_t *request, size_t length,
                       uint8_t *response, size_t capacity, uint32_t *reply_to);

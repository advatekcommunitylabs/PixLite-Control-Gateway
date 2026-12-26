#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "pg_adar_discovery_wire.h"

enum {
    ADAR_PORT = 49151,
    ADAR_MAC_BYTES = PG_ADAR_MAC,
    ADAR_MAX_EXCLUDED = PG_ADAR_MAX_EXCLUDED,
    ADAR_REQUEST_BYTES = PG_ADAR_REQUEST,
    ADAR_HEADER_BYTES = PG_ADAR_HEADER,
    ADAR_MAX_RESPONSE_BYTES = PG_ADAR_MAX_RESPONSE,
    ADAR_NETWORK_RESPONSE_BYTES = 20,
    ADAR_NETWORK_OK = 0,
    ADAR_NETWORK_NOT_VALID = 1,
    ADAR_NETWORK_NOT_AUTHORISED = 2,
    ADAR_NETWORK_NOT_PERMANENT = 10
};

#define ADAR_PIXLITE_MK3_FAMILY UINT32_C(0x50697833)
#define ADAR_WILDCARD UINT32_MAX
#define ADAR_DEVICE_GROUP UINT32_C(0xeffffb01)
#define ADAR_CLIENT_GROUP UINT32_C(0xeffffb02)

typedef struct {
    uint32_t family;
    uint32_t oem;
    uint8_t first_mac[ADAR_MAC_BYTES];
    uint8_t last_mac[ADAR_MAC_BYTES];
    uint16_t excluded_count;
    uint8_t excluded[ADAR_MAX_EXCLUDED][ADAR_MAC_BYTES];
} adar_request_t;

/* Zero length or false means an invalid packet. Decoding never publishes partial fields. */
size_t adar_encode_request(const adar_request_t *request, uint8_t *packet, size_t capacity);
bool adar_decode_request(const uint8_t *packet, size_t length, adar_request_t *request);
bool adar_matches_request(const adar_request_t *request, uint32_t family, uint32_t oem,
                          const uint8_t mac[ADAR_MAC_BYTES]);

/* Framing only. The caller must still validate UTF-8, JSON and the identity schema. */
bool adar_response_payload(const uint8_t *packet, size_t length,
                           const uint8_t **payload, size_t *payload_length);
size_t adar_encode_response(const uint8_t *payload, size_t length, uint8_t *packet, size_t capacity);

typedef struct {
    uint8_t mac[ADAR_MAC_BYTES];
    bool permanent, automatic;
    uint32_t address, netmask, gateway;
} adar_network_request_t;
bool adar_network_request_targets(const uint8_t *packet, size_t length, const uint8_t mac[ADAR_MAC_BYTES]);
bool adar_decode_network_request(const uint8_t *packet, size_t length, adar_network_request_t *request);
size_t adar_encode_network_response(const uint8_t mac[ADAR_MAC_BYTES], uint16_t result,
                                    uint8_t *packet, size_t capacity);

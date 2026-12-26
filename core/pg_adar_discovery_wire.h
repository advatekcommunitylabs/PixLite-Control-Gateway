/* SPDX-License-Identifier: MIT */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ADAR V20211022 discovery framing, shared with the single-file Arduino
 * builds. No allocation, SDK types or native struct layout on the wire. */
enum {
    PG_ADAR_HEADER = 12, PG_ADAR_REQUEST = 34, PG_ADAR_MAX_EXCLUDED = 50,
    PG_ADAR_MAC = 6, PG_ADAR_MAX_RESPONSE = 1400
};

static inline void pg_adar_write16(uint8_t *out, uint16_t value)
{
    out[0] = (uint8_t)(value >> 8);
    out[1] = (uint8_t)value;
}

static inline void pg_adar_write32(uint8_t *out, uint32_t value)
{
    pg_adar_write16(out, (uint16_t)(value >> 16));
    pg_adar_write16(out + 2, (uint16_t)value);
}

static inline bool pg_adar_header(const uint8_t *packet, size_t length, uint16_t id)
{
    return packet && length >= PG_ADAR_HEADER && !memcmp(packet, "DiscProt", 8) &&
        packet[8] == (uint8_t)(id >> 8) && packet[9] == (uint8_t)id &&
        packet[10] == 1 && packet[11] == 1;
}

static inline void pg_adar_write_header(uint8_t *packet, uint16_t id)
{
    memcpy(packet, "DiscProt", 8);
    pg_adar_write16(packet + 8, id);
    pg_adar_write16(packet + 10, 0x0101);
}

/* Exclusions are packed six-byte addresses, not ASCII and not a native
 * struct. Validate all bounds before exposing any packet bytes. */
static inline size_t pg_adar_discovery_request(uint32_t family, uint32_t oem,
    const uint8_t first[PG_ADAR_MAC], const uint8_t last[PG_ADAR_MAC],
    const uint8_t *excluded, unsigned count, uint8_t *packet, size_t capacity)
{
    if (!packet || !first || !last || count > PG_ADAR_MAX_EXCLUDED ||
        (count && !excluded) || memcmp(first, last, PG_ADAR_MAC) > 0) return 0;
    const size_t size = PG_ADAR_REQUEST + (size_t)count * PG_ADAR_MAC;
    if (capacity < size) return 0;
    pg_adar_write_header(packet, 0x1201);
    pg_adar_write32(packet + 12, family);
    pg_adar_write32(packet + 16, oem);
    memcpy(packet + 20, first, PG_ADAR_MAC);
    memcpy(packet + 26, last, PG_ADAR_MAC);
    pg_adar_write16(packet + 32, (uint16_t)count);
    if (count) memcpy(packet + PG_ADAR_REQUEST, excluded, (size_t)count * PG_ADAR_MAC);
    return size;
}

static inline bool pg_adar_discovery_payload(const uint8_t *packet, size_t length,
    const uint8_t **payload, size_t *payload_length)
{
    if (!payload || !payload_length || length <= PG_ADAR_HEADER ||
        length > PG_ADAR_MAX_RESPONSE || !pg_adar_header(packet, length, 0x2102)) return false;
    *payload = packet + PG_ADAR_HEADER;
    *payload_length = length - PG_ADAR_HEADER;
    return true;
}

static inline int pg_adar_hex(uint8_t c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Exactly twelve ASCII hex digits; signs, whitespace and prefixes are
 * not part of a device identity. Never publish a partial decoded MAC. */
static inline bool pg_adar_mac12(const char *text, uint8_t out[PG_ADAR_MAC])
{
    if (!text || !out) return false;
    uint8_t decoded[PG_ADAR_MAC];
    for (unsigned i = 0; i < PG_ADAR_MAC; ++i) {
        int hi = pg_adar_hex((uint8_t)*text++);
        if (hi < 0) return false;
        int lo = pg_adar_hex((uint8_t)*text++);
        if (lo < 0) return false;
        decoded[i] = (uint8_t)((hi << 4) | lo);
    }
    if (*text) return false;
    memcpy(out, decoded, PG_ADAR_MAC);
    return true;
}

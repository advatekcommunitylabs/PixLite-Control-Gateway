#include "adar_wire.h"

#include <string.h>

/* ADAR V20211022, sections 5.1.1 and 5.1.2. Offsets are on-wire, never native structs. */
enum {
    MESSAGE = 8, VERSION = 10, FAMILY = 12, OEM = 16, FIRST_MAC = 20,
    LAST_MAC = 26, COUNT = 32, REQUEST_ID = 0x1201, RESPONSE_ID = 0x2102, WIRE_VERSION = 0x0101
};

static const uint8_t magic[] = {'D', 'i', 's', 'c', 'P', 'r', 'o', 't'};

static uint16_t read16(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] << 8 | bytes[1]);
}

static uint32_t read32(const uint8_t *bytes)
{
    return (uint32_t)read16(bytes) << 16 | read16(bytes + 2);
}

static void write16(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)(value >> 8);
    bytes[1] = (uint8_t)value;
}

static void write32(uint8_t *bytes, uint32_t value)
{
    write16(bytes, (uint16_t)(value >> 16));
    write16(bytes + 2, (uint16_t)value);
}

static bool valid_header(const uint8_t *packet, size_t length, uint16_t id)
{
    return packet != NULL && length >= ADAR_HEADER_BYTES &&
        memcmp(packet, magic, sizeof(magic)) == 0 &&
        read16(packet + MESSAGE) == id && read16(packet + VERSION) == WIRE_VERSION;
}

static bool valid_request(const adar_request_t *request)
{
    return request != NULL && request->excluded_count <= ADAR_MAX_EXCLUDED &&
        memcmp(request->first_mac, request->last_mac, ADAR_MAC_BYTES) <= 0;
}

bool adar_network_request_targets(const uint8_t *packet, size_t length, const uint8_t mac[ADAR_MAC_BYTES])
{
    return mac && length >= ADAR_HEADER_BYTES + ADAR_MAC_BYTES &&
        valid_header(packet, length, 0x1203) && memcmp(packet + ADAR_HEADER_BYTES, mac, ADAR_MAC_BYTES) == 0;
}

bool adar_decode_network_request(const uint8_t *packet, size_t length, adar_network_request_t *request)
{
    if (!request || !valid_header(packet, length, 0x1203) || length < 20 ||
        (packet[19] != 0 && packet[19] != 3) || length != (packet[19] == 3 ? 20u : 32u)) return false;
    adar_network_request_t decoded = {.permanent = packet[18] != 0, .automatic = packet[19] == 3};
    memcpy(decoded.mac, packet + 12, ADAR_MAC_BYTES);
    if (!decoded.automatic) {
        decoded.address = read32(packet + 20);
        decoded.netmask = read32(packet + 24);
        decoded.gateway = read32(packet + 28);
    }
    *request = decoded;
    return true;
}

size_t adar_encode_network_response(const uint8_t mac[ADAR_MAC_BYTES], uint16_t result,
                                    uint8_t *packet, size_t capacity)
{
    if (!mac || !packet || capacity < ADAR_NETWORK_RESPONSE_BYTES ||
        (result > ADAR_NETWORK_NOT_AUTHORISED && result != ADAR_NETWORK_NOT_PERMANENT)) return 0;
    memcpy(packet, magic, sizeof(magic));
    write16(packet + MESSAGE, 0x2104);
    write16(packet + VERSION, WIRE_VERSION);
    memcpy(packet + 12, mac, ADAR_MAC_BYTES);
    write16(packet + 18, result);
    return ADAR_NETWORK_RESPONSE_BYTES;
}

size_t adar_encode_request(const adar_request_t *request, uint8_t *packet, size_t capacity)
{
    if (packet == NULL || !valid_request(request)) return 0;
    const size_t excluded_bytes = (size_t)request->excluded_count * ADAR_MAC_BYTES;
    const size_t length = ADAR_REQUEST_BYTES + excluded_bytes;
    if (capacity < length) return 0;

    memcpy(packet, magic, sizeof(magic));
    write16(packet + MESSAGE, REQUEST_ID);
    write16(packet + VERSION, WIRE_VERSION);
    write32(packet + FAMILY, request->family);
    write32(packet + OEM, request->oem);
    memcpy(packet + FIRST_MAC, request->first_mac, ADAR_MAC_BYTES);
    memcpy(packet + LAST_MAC, request->last_mac, ADAR_MAC_BYTES);
    write16(packet + COUNT, request->excluded_count);
    memcpy(packet + ADAR_REQUEST_BYTES, request->excluded, excluded_bytes);
    return length;
}

bool adar_decode_request(const uint8_t *packet, size_t length, adar_request_t *request)
{
    if (request == NULL || length < ADAR_REQUEST_BYTES || !valid_header(packet, length, REQUEST_ID)) return false;
    const uint16_t count = read16(packet + COUNT);
    if (count > ADAR_MAX_EXCLUDED || length != ADAR_REQUEST_BYTES + (size_t)count * ADAR_MAC_BYTES ||
        memcmp(packet + FIRST_MAC, packet + LAST_MAC, ADAR_MAC_BYTES) > 0) return false;

    *request = (adar_request_t){
        .family = read32(packet + FAMILY), .oem = read32(packet + OEM), .excluded_count = count,
    };
    memcpy(request->first_mac, packet + FIRST_MAC, ADAR_MAC_BYTES);
    memcpy(request->last_mac, packet + LAST_MAC, ADAR_MAC_BYTES);
    memcpy(request->excluded, packet + ADAR_REQUEST_BYTES, (size_t)count * ADAR_MAC_BYTES);
    return true;
}

bool adar_matches_request(const adar_request_t *request, uint32_t family, uint32_t oem,
                          const uint8_t mac[ADAR_MAC_BYTES])
{
    if (mac == NULL || !valid_request(request) ||
        (request->family != ADAR_WILDCARD && request->family != family) ||
        (request->oem != ADAR_WILDCARD && request->oem != oem) ||
        memcmp(mac, request->first_mac, ADAR_MAC_BYTES) < 0 ||
        memcmp(mac, request->last_mac, ADAR_MAC_BYTES) > 0) return false;

    for (size_t i = 0; i < request->excluded_count; i++) {
        if (memcmp(mac, request->excluded[i], ADAR_MAC_BYTES) == 0) return false;
    }
    return true;
}

bool adar_response_payload(const uint8_t *packet, size_t length,
                           const uint8_t **payload, size_t *payload_length)
{
    if (payload == NULL || payload_length == NULL || length <= ADAR_HEADER_BYTES ||
        length > ADAR_MAX_RESPONSE_BYTES || !valid_header(packet, length, RESPONSE_ID)) return false;
    *payload = packet + ADAR_HEADER_BYTES;
    *payload_length = length - ADAR_HEADER_BYTES;
    return true;
}

size_t adar_encode_response(const uint8_t *payload, size_t length, uint8_t *packet, size_t capacity)
{
    if (payload == NULL || packet == NULL || length == 0 ||
        length > ADAR_MAX_RESPONSE_BYTES - ADAR_HEADER_BYTES || capacity < ADAR_HEADER_BYTES + length) return 0;
    memmove(packet + ADAR_HEADER_BYTES, payload, length);
    memcpy(packet, magic, sizeof(magic));
    write16(packet + MESSAGE, RESPONSE_ID);
    write16(packet + VERSION, WIRE_VERSION);
    return ADAR_HEADER_BYTES + length;
}

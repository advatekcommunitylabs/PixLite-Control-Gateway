#include "adar_panel_reply.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"

bool adar_panel_identity_valid(const adar_panel_identity_t *identity)
{
    return identity != NULL && identity->family != 0 && identity->family != ADAR_WILDCARD &&
        identity->oem != ADAR_WILDCARD && (identity->a4s_compatibility ?
        identity->family == ADAR_PIXLITE_MK3_FAMILY && identity->oem == 0 && identity->firmware_check_bit == 0 :
        identity->family != ADAR_PIXLITE_MK3_FAMILY);
}

static bool valid_text(const char *value)
{
    if (value == NULL || value[0] == 0) return false;
    for (size_t i = 0; i < 64; ++i) {
        if (value[i] == 0) return true;
        if (value[i] < 32 || value[i] > 126) return false;
    }
    return false;
}

static void format_address(uint32_t value, char text[16])
{
    snprintf(text, 16, "%u.%u.%u.%u", (unsigned)(value >> 24), (unsigned)((value >> 16) & 255),
             (unsigned)((value >> 8) & 255), (unsigned)(value & 255));
}

static uint32_t reply_destination(const adar_panel_interface_t *interface, uint32_t received_on)
{
    if (received_on == ADAR_DEVICE_GROUP) return ADAR_CLIENT_GROUP;
    if (received_on == UINT32_MAX) return received_on;
    const uint32_t host_mask = ~interface->netmask;
    if (interface->netmask == 0 || host_mask < 3 || (host_mask & (host_mask + 1)) != 0) return 0;
    const uint32_t broadcast = interface->address | host_mask;
    return received_on == broadcast ? broadcast : 0;
}

size_t adar_panel_reply(const adar_panel_identity_t *identity, const adar_panel_interface_t *interface,
                       uint32_t received_on, const uint8_t *request, size_t length,
                       uint8_t *response, size_t capacity, uint32_t *reply_to)
{
    if (!adar_panel_identity_valid(identity) || interface == NULL || response == NULL ||
        reply_to == NULL || capacity <= ADAR_HEADER_BYTES || !valid_text(interface->version) ||
        !valid_text(interface->nickname)) return 0;
    const uint32_t first_octet = interface->address >> 24;
    static const uint8_t zero_mac[ADAR_MAC_BYTES] = {0};
    if (first_octet == 0 || first_octet == 127 || first_octet >= 224 ||
        (interface->mac[0] & 1) || memcmp(interface->mac, zero_mac, sizeof(zero_mac)) == 0) return 0;

    const uint32_t destination = reply_destination(interface, received_on);
    adar_request_t filter;
    if (!destination || !adar_decode_request(request, length, &filter) ||
        !adar_matches_request(&filter, identity->family, identity->oem, interface->mac)) return 0;

    const uint8_t *mac = interface->mac;
    char mac_text[13], ip[16], mask[16], gateway[16];
    snprintf(mac_text, sizeof(mac_text), "%02X%02X%02X%02X%02X%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    format_address(interface->address, ip);
    format_address(interface->netmask, mask);
    format_address(interface->gateway, gateway);
    if (capacity > ADAR_MAX_RESPONSE_BYTES) capacity = ADAR_MAX_RESPONSE_BYTES;
    char *payload = (char *)response + ADAR_HEADER_BYTES;
    cJSON *json = cJSON_CreateObject();
    const bool encoded = json != NULL &&
        cJSON_AddNumberToObject(json, "prodFamily", identity->family) &&
        cJSON_AddNumberToObject(json, "oem", identity->oem) &&
        cJSON_AddStringToObject(json, "macAddr", mac_text) &&
        cJSON_AddStringToObject(json, "ipMode", interface->automatic_ip ? "DHCP/AutoIP" : "Static") &&
        cJSON_AddStringToObject(json, "ipAddr", ip) &&
        cJSON_AddStringToObject(json, "netmask", mask) &&
        cJSON_AddStringToObject(json, "gateway", gateway) &&
        cJSON_AddStringToObject(json, "prodName", identity->a4s_compatibility ? "PixLite A4-S Mk3" : "YC-SM43P Touch Panel") &&
        cJSON_AddStringToObject(json, "prodFamilyName", identity->a4s_compatibility ? "PixLite Mk3" : "Advatek Touch Panel") &&
        cJSON_AddNumberToObject(json, "fwCheckBit", identity->firmware_check_bit) &&
        cJSON_AddBoolToObject(json, "inEmergRecovery", false) &&
        cJSON_AddBoolToObject(json, "hasWebIf", !identity->a4s_compatibility && interface->web_ready) &&
        cJSON_AddBoolToObject(json, "authReqd", !identity->a4s_compatibility && interface->web_ready) &&
        cJSON_AddArrayToObject(json, "apiVer") &&
        cJSON_AddStringToObject(json, "fwVer", interface->version) &&
        cJSON_AddStringToObject(json, "nickname", interface->nickname) &&
        cJSON_PrintPreallocated(json, payload, (int)(capacity - ADAR_HEADER_BYTES), false);
    cJSON_Delete(json);
    if (!encoded) return 0;
    const size_t size = adar_encode_response((uint8_t *)payload, strlen(payload), response, capacity);
    if (size) *reply_to = destination;
    return size;
}

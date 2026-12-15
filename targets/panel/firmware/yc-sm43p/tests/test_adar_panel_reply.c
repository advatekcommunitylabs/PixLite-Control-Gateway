#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "../main/adar_panel_reply.h"

static void expect_text(const cJSON *json, const char *key, const char *expected)
{
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, key));
    assert(value != NULL && strcmp(value, expected) == 0);
}

int main(void)
{
    /* These identifiers are fixtures only. They are not assigned to the product. */
    const adar_panel_identity_t identity = {.family = 0x01020304, .oem = 23, .firmware_check_bit = 4};
    adar_panel_interface_t panel = {
        .address = 0xc0a8014d, .netmask = 0xffffff00, .gateway = 0xc0a80101,
        .mac = {2, 0, 0, 0, 0, 5}, .version = "0.5.0", .nickname = "Lobby \"A\"",
        .automatic_ip = true, .web_ready = true,
    };
    adar_request_t filter = {.family = ADAR_WILDCARD, .oem = ADAR_WILDCARD};
    memset(filter.last_mac, 255, sizeof(filter.last_mac));
    uint8_t request[ADAR_REQUEST_BYTES + ADAR_MAC_BYTES];
    uint8_t reply[ADAR_MAX_RESPONSE_BYTES];
    uint32_t destination = 0;
    const size_t request_size = adar_encode_request(&filter, request, sizeof(request));
    assert(request_size == ADAR_REQUEST_BYTES);
    size_t length = adar_panel_reply(&identity, &panel, ADAR_DEVICE_GROUP, request, request_size,
                                     reply, sizeof(reply), &destination);
    assert(destination == ADAR_CLIENT_GROUP);
    const uint8_t *payload = NULL;
    size_t payload_size = 0;
    assert(adar_response_payload(reply, length, &payload, &payload_size));
    cJSON *json = cJSON_ParseWithLengthOpts((const char *)payload, payload_size + 1, NULL, true);
    assert(cJSON_IsObject(json));
    assert(cJSON_GetArraySize(json) == 16);
    assert(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(json, "prodFamily")) == identity.family);
    assert(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(json, "oem")) == identity.oem);
    assert(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(json, "fwCheckBit")) == identity.firmware_check_bit);
    expect_text(json, "macAddr", "020000000005");
    expect_text(json, "ipAddr", "192.168.1.77");
    expect_text(json, "netmask", "255.255.255.0");
    expect_text(json, "gateway", "192.168.1.1");
    expect_text(json, "ipMode", "DHCP/AutoIP");
    expect_text(json, "prodName", "YC-SM43P Touch Panel");
    expect_text(json, "prodFamilyName", "Advatek Touch Panel");
    expect_text(json, "fwVer", "0.5.0");
    expect_text(json, "nickname", "Lobby \"A\"");
    assert(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(json, "inEmergRecovery")));
    assert(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(json, "hasWebIf")));
    assert(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(json, "authReqd")));
    const cJSON *api = cJSON_GetObjectItemCaseSensitive(json, "apiVer");
    assert(cJSON_IsArray(api) && cJSON_GetArraySize(api) == 0);
    cJSON_Delete(json);

    filter.family = identity.family;
    filter.oem = identity.oem;
    memcpy(filter.first_mac, panel.mac, sizeof(panel.mac));
    memcpy(filter.last_mac, panel.mac, sizeof(panel.mac));
    assert(adar_encode_request(&filter, request, sizeof(request)) == request_size);
    assert(adar_panel_reply(&identity, &panel, 0xc0a801ff, request, request_size,
                            reply, sizeof(reply), &destination) && destination == 0xc0a801ff);
    assert(!adar_panel_reply(&identity, &panel, panel.address, request, request_size,
                             reply, sizeof(reply), &destination) && destination == 0xc0a801ff);
    panel.address = 0xc0a8024d;
    assert(!adar_panel_reply(&identity, &panel, 0xc0a801ff, request, request_size,
                             reply, sizeof(reply), &destination));
    panel.automatic_ip = panel.web_ready = false;
    length = adar_panel_reply(&identity, &panel, UINT32_MAX, request, request_size,
                              reply, sizeof(reply), &destination);
    assert(destination == UINT32_MAX && adar_response_payload(reply, length, &payload, &payload_size));
    json = cJSON_ParseWithLengthOpts((const char *)payload, payload_size + 1, NULL, true);
    expect_text(json, "ipAddr", "192.168.2.77");
    expect_text(json, "ipMode", "Static");
    assert(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(json, "hasWebIf")));
    assert(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(json, "authReqd")));
    cJSON_Delete(json);

    assert(!adar_panel_reply(&identity, &panel, ADAR_DEVICE_GROUP, request, request_size,
                             reply, 32, &destination));
    assert(!adar_panel_reply(&identity, &panel, ADAR_DEVICE_GROUP, request, request_size - 1,
                             reply, sizeof(reply), &destination));
    const adar_panel_identity_t pixlite = {.family = ADAR_PIXLITE_MK3_FAMILY};
    assert(!adar_panel_identity_valid(NULL) && !adar_panel_identity_valid(&pixlite));
    filter.oem++;
    assert(adar_encode_request(&filter, request, sizeof(request)) == request_size);
    assert(!adar_panel_reply(&identity, &panel, ADAR_DEVICE_GROUP, request, request_size,
                             reply, sizeof(reply), &destination));
    filter.oem = identity.oem;
    filter.excluded_count = 1;
    memcpy(filter.excluded[0], panel.mac, sizeof(panel.mac));
    assert(adar_encode_request(&filter, request, sizeof(request)) == sizeof(request));
    assert(!adar_panel_reply(&identity, &panel, ADAR_DEVICE_GROUP, request, sizeof(request),
                             reply, sizeof(reply), &destination));
    adar_panel_identity_t compatibility = {.family = ADAR_PIXLITE_MK3_FAMILY, .oem = 0, .a4s_compatibility = true};
    filter = (adar_request_t){.family = ADAR_WILDCARD, .oem = 0};
    memset(filter.last_mac, 255, sizeof(filter.last_mac));
    assert(adar_encode_request(&filter, request, sizeof(request)) == request_size);
    panel.web_ready = true;
    length = adar_panel_reply(&compatibility, &panel, ADAR_DEVICE_GROUP, request, request_size, reply, sizeof(reply), &destination);
    assert(adar_response_payload(reply, length, &payload, &payload_size));
    json = cJSON_ParseWithLengthOpts((const char *)payload, payload_size + 1, NULL, true);
    expect_text(json, "prodName", "PixLite A4-S Mk3"); expect_text(json, "macAddr", "020000000005");
    expect_text(json, "nickname", "Lobby \"A\""); expect_text(json, "fwVer", "0.5.0");
    assert(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(json, "authReqd")) &&
        cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(json, "hasWebIf")) &&
        cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(json, "inEmergRecovery")) &&
        cJSON_GetArraySize(cJSON_GetObjectItemCaseSensitive(json, "apiVer")) == 0);
    cJSON_Delete(json);
    compatibility.oem = 1; assert(!adar_panel_identity_valid(&compatibility));
    puts("Panel ADAR responses, live fields, routing, silence and explicit A4-S compatibility identity passed.");
}

#include "adar-socket-host.h"
#include "../main/adar_discovery.c"

static void reset(void)
{
    link = true; no_interface = fail_socket = fail_bind = fail_option = fail_send = fail_receive = false;
    opens = closes = sends = receives = options = 0; clock_us = 0;
    reply_count = replied = cap = 0;
    assert(parse_ip(AF_INET, "192.0.2.10", &info.ip));
    assert(parse_ip(AF_INET, "255.255.255.0", &info.netmask));
}

int main(void)
{
    cJSON *devices = NULL;
    reset(); reply_count = 3;
    assert(adar_discover_pixlites(&devices) == ESP_OK && cJSON_GetArraySize(devices) == 1);
    assert(!strcmp(cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetArrayItem(devices, 0), "mac")), "02ABCDEF0001"));
    assert(opens == 1 && closes == 1 && sends == 3 && options == 5 && clock_us == 1500000);
    struct in_addr multicast, broadcast;
    assert(parse_ip(AF_INET, "239.255.251.1", &multicast));
    assert(parse_ip(AF_INET, "255.255.255.255", &broadcast));
    assert(destinations[0] == multicast.s_addr && destinations[1] == multicast.s_addr && destinations[2] == broadcast.s_addr);
    assert(excluded_counts[0] == 1 && excluded_counts[1] == 2 && excluded_counts[2] == 2);
    cJSON_Delete(devices);
    reset(); cap = 1; reply_count = 20;
    assert(adar_discover_pixlites(&devices) == ESP_OK && cJSON_GetArraySize(devices) == 16);
    assert(replied == 16 && sends == 2 && closes == 1);
    cJSON_Delete(devices);
    reset();
    assert(adar_discover_pixlites(&devices) == ESP_OK && cJSON_GetArraySize(devices) == 0 && sends == 3);
    cJSON_Delete(devices);
    for (unsigned fault = 0; fault < 8; ++fault) {
        reset(); devices = (cJSON *)(uintptr_t)1;
        switch (fault) {
        case 0: link = false; break; case 1: no_interface = true; break;
        case 2: info.ip.addr = 0; break; case 3: fail_socket = true; break;
        case 4: fail_bind = true; break; case 5: fail_option = true; break;
        case 6: fail_send = true; break; case 7: fail_receive = true; break;
        }
        assert(adar_discover_pixlites(&devices) != ESP_OK && !devices);
        assert(closes == (fault > 3 ? 1 : 0));
    }
    reset(); devices = cJSON_CreateArray();
    adar_request_t request = {.family = ADAR_PIXLITE_MK3_FAMILY, .oem = ADAR_WILDCARD};
    memset(request.last_mac, 255, sizeof(request.last_mac));
    uint8_t packet[ADAR_MAX_RESPONSE_BYTES + 2];
    size_t length = adar_encode_response((const uint8_t *)reply, strlen(reply), packet, sizeof(packet));
    struct sockaddr_in sender = {.sin_family = AF_INET};
    assert(parse_ip(AF_INET, "192.0.2.99", &sender.sin_addr));
    assert(collect(packet, length, &sender, &request, devices) == ESP_OK && cJSON_GetArraySize(devices) == 0);
    assert(parse_ip(AF_INET, "192.0.2.44", &sender.sin_addr));
    packet[0] = 'X';
    assert(collect(packet, length, &sender, &request, devices) == ESP_OK && cJSON_GetArraySize(devices) == 0);
    const char *invalid[] = {
        "{", "{\"prodFamily\":1}",
        "{\"prodFamily\":1349089331,\"ipAddr\":\"192.0.2.44\",\"macAddr\":\"02ABCDEF0001\",\"prodName\":\"   \"}",
        "{\"prodFamily\":1349089331,\"ipAddr\":\"192.0.2.44\",\"macAddr\":\"02ABCDEF0001\",\"prodName\":\"PixLite A4-S Mk3\",\"apiVer\":[]}",
        "{\"prodFamily\":1349089331,\"prodFamily\":1349089331,\"ipAddr\":\"192.0.2.44\",\"macAddr\":\"02ABCDEF0001\",\"prodName\":\"PixLite\"}",
        "{\"prodFamily\":1349089331,\"ipAddr\":\"192.0.2.44\",\"macAddr\":\"01ABCDEF0001\",\"prodName\":\"PixLite\"}",
    };
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(*invalid); ++i) {
        length = adar_encode_response((const uint8_t *)invalid[i], strlen(invalid[i]), packet, sizeof(packet));
        assert(collect(packet, length, &sender, &request, devices) == ESP_OK && cJSON_GetArraySize(devices) == 0);
    }
    const char *padded_t8 = "{\"prodFamily\":1349089331,\"ipAddr\":\"192.0.2.44\","
        "\"macAddr\":\"02ABCDEF0001\",\"prodName\":\" PixLite T8-S Mk3  \"}";
    length = adar_encode_response((const uint8_t *)padded_t8, strlen(padded_t8), packet, sizeof(packet));
    assert(collect(packet, length, &sender, &request, devices) == ESP_OK && cJSON_GetArraySize(devices) == 1);
    const char *model = cJSON_GetStringValue(unique_member(cJSON_GetArrayItem(devices, 0), "model"));
    assert(model && !strcmp(model, "PixLite T8-S Mk3") && panel_profile_valid_label(model, 64));
    cJSON_Delete(devices);
    puts("Actual ADAR scanner passed Ethernet binding, multicast then limited broadcast, identity checks, exclusions, 16-device cap, bounded empty scan and socket failure closure.");
}

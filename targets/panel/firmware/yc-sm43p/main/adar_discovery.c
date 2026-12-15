#include "adar_discovery.h"

#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "adar_wire.h"
#include "board_ethernet_ch390.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "lwip/sockets.h"

enum { DISCOVERY_DEVICES = 16, DISCOVERY_CYCLE_US = 500000 };

static bool bounded_json(const char *text, size_t length)
{
    unsigned depth = 0;
    bool quoted = false;
    if (memchr(text, 0, length) || strstr(text, "\\u0000")) return false;
    for (size_t i = 0; i < length; ++i) {
        const char byte = text[i];
        if (quoted && byte == '\\') {
            ++i;
        } else if (byte == '"') {
            quoted = !quoted;
        } else if (!quoted && (byte == '{' || byte == '[')) {
            if (++depth > 6) return false;
        } else if (!quoted && (byte == '}' || byte == ']')) {
            if (depth == 0) return false;
            --depth;
        }
    }
    return depth == 0 && !quoted;
}

static const cJSON *unique_member(const cJSON *json, const char *key)
{
    const cJSON *found = NULL;
    for (const cJSON *entry = json->child; entry != NULL; entry = entry->next) {
        if (entry->string == NULL || strcmp(entry->string, key) != 0) continue;
        if (found != NULL) return NULL;
        found = entry;
    }
    return found;
}

static int digit(char value)
{
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    return -1;
}

static bool parse_mac(const char *text, uint8_t mac[ADAR_MAC_BYTES])
{
    if (text == NULL || strlen(text) != ADAR_MAC_BYTES * 2) return false;
    bool nonzero = false;
    for (size_t i = 0; i < ADAR_MAC_BYTES; ++i) {
        const int high = digit(text[i * 2]);
        const int low = digit(text[i * 2 + 1]);
        if (high < 0 || low < 0) return false;
        mac[i] = (uint8_t)(high * 16 + low);
        nonzero |= mac[i] != 0;
    }
    return nonzero && !(mac[0] & 1);
}

static bool copy_model(const char *name, char model[64])
{
    if (name == NULL) return false;
    size_t length = strnlen(name, 64);
    if (length == 64) return false;
    for (size_t i = 0; i < length; ++i)
        if ((unsigned char)name[i] < 32 || (unsigned char)name[i] > 126) return false;
    while (length && name[length - 1] == ' ') --length;
    while (length && *name == ' ') { ++name; --length; }
    if (!length) return false;
    memcpy(model, name, length);
    model[length] = '\0';
    return true;
}

static esp_err_t collect(uint8_t *packet, size_t length, const struct sockaddr_in *sender,
                        adar_request_t *request, cJSON *devices)
{
    const uint8_t *payload;
    size_t payload_length;
    if (!adar_response_payload(packet, length, &payload, &payload_length)) return ESP_OK;
    packet[length] = 0;
    if (!bounded_json((const char *)payload, payload_length)) return ESP_OK;
    cJSON *response = cJSON_ParseWithLengthOpts((const char *)payload, payload_length + 1, NULL, true);
    esp_err_t result = ESP_OK;
    if (cJSON_IsObject(response)) {
        const cJSON *family = unique_member(response, "prodFamily");
        const cJSON *apis = unique_member(response, "apiVer");
        const char *address = cJSON_GetStringValue(unique_member(response, "ipAddr"));
        const char *model = cJSON_GetStringValue(unique_member(response, "prodName"));
        const char *mac_text = cJSON_GetStringValue(unique_member(response, "macAddr"));
        struct in_addr ip;
        uint8_t mac[ADAR_MAC_BYTES];
        char display_model[64];
        if (cJSON_IsNumber(family) && family->valuedouble == ADAR_PIXLITE_MK3_FAMILY &&
            (!cJSON_IsArray(apis) || cJSON_GetArraySize(apis) != 0) &&
            address != NULL && inet_pton(AF_INET, address, &ip) == 1 &&
            ip.s_addr == sender->sin_addr.s_addr && copy_model(model, display_model) && parse_mac(mac_text, mac) &&
            adar_matches_request(request, ADAR_PIXLITE_MK3_FAMILY, 0, mac)) {
            cJSON *entry = cJSON_CreateObject();
            if (entry == NULL || !cJSON_AddStringToObject(entry, "mac", mac_text) ||
                !cJSON_AddStringToObject(entry, "ip", address) ||
                !cJSON_AddStringToObject(entry, "model", display_model) || !cJSON_AddItemToArray(devices, entry)) {
                cJSON_Delete(entry);
                result = ESP_ERR_NO_MEM;
            } else {
                memcpy(request->excluded[request->excluded_count++], mac, ADAR_MAC_BYTES);
            }
        }
    }
    cJSON_Delete(response);
    return result;
}

esp_err_t adar_discover_pixlites(cJSON **devices)
{
    if (devices == NULL) return ESP_ERR_INVALID_ARG;
    *devices = NULL;
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    esp_netif_ip_info_t info;
    if (!board_ethernet_ch390_link_up() || interface == NULL ||
        esp_netif_get_ip_info(interface, &info) != ESP_OK || info.ip.addr == 0) return ESP_ERR_INVALID_STATE;

    cJSON *found = cJSON_CreateArray();
    if (found == NULL) return ESP_ERR_NO_MEM;
    const int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    esp_err_t result = ESP_FAIL;
    if (fd >= 0) {
        const struct sockaddr_in source = {.sin_family = AF_INET, .sin_addr.s_addr = INADDR_ANY};
        const struct in_addr outgoing = {.s_addr = info.ip.addr};
        struct ip_mreq membership = {.imr_interface = outgoing};
        inet_pton(AF_INET, "239.255.251.2", &membership.imr_multiaddr);
        const struct timeval timeout = {.tv_usec = 50000};
        const uint8_t ttl = 1;
        const int enabled = 1;
        if (bind(fd, (const struct sockaddr *)&source, sizeof(source)) == 0 &&
            setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, &outgoing, sizeof(outgoing)) == 0 &&
            setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &membership, sizeof(membership)) == 0 &&
            setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl)) == 0 &&
            setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) == 0 &&
            setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0) {
            adar_request_t request = {.family = ADAR_PIXLITE_MK3_FAMILY, .oem = ADAR_WILDCARD};
            /* Never adopt this panel, including in its explicit A4-S mode. */
            if (esp_netif_get_mac(interface, request.excluded[0]) != ESP_OK) {
                close(fd); cJSON_Delete(found); return ESP_FAIL;
            }
            request.excluded_count = 1;
            memset(request.last_mac, 255, sizeof(request.last_mac));
            uint8_t *packet = malloc(ADAR_MAX_RESPONSE_BYTES + 2);
            result = packet == NULL ? ESP_ERR_NO_MEM : ESP_OK;
            for (unsigned cycle = 0; result == ESP_OK && cycle < 3 && request.excluded_count < DISCOVERY_DEVICES + 1; ++cycle) {
                if (!board_ethernet_ch390_link_up()) { result = ESP_ERR_INVALID_STATE; break; }
                struct sockaddr_in destination = {.sin_family = AF_INET, .sin_port = htons(ADAR_PORT)};
                if (cycle < 2) {
                    inet_pton(AF_INET, "239.255.251.1", &destination.sin_addr);
                } else {
                    /* ADAR V20211022 section 4 requires limited broadcast. */
                    inet_pton(AF_INET, "255.255.255.255", &destination.sin_addr);
                }
                const size_t length = adar_encode_request(&request, packet, ADAR_MAX_RESPONSE_BYTES);
                if (length == 0 || sendto(fd, packet, length, 0, (struct sockaddr *)&destination, sizeof(destination)) != (ssize_t)length) {
                    result = ESP_FAIL;
                    break;
                }
                const int64_t end = esp_timer_get_time() + DISCOVERY_CYCLE_US;
                while (result == ESP_OK && request.excluded_count < DISCOVERY_DEVICES + 1 && esp_timer_get_time() < end) {
                    struct sockaddr_in sender = {0};
                    socklen_t sender_size = sizeof(sender);
                    const ssize_t received = recvfrom(fd, packet, ADAR_MAX_RESPONSE_BYTES + 1, 0, (struct sockaddr *)&sender, &sender_size);
                    if (received > 0 && sender_size == sizeof(sender) && sender.sin_family == AF_INET) {
                        result = collect(packet, (size_t)received, &sender, &request, found);
                    } else if (received < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                        result = ESP_FAIL;
                    }
                }
            }
            free(packet);
        }
        close(fd);
    }
    if (result == ESP_OK) *devices = found;
    else cJSON_Delete(found);
    return result;
}

esp_err_t adar_discover_roster(adar_roster_t *roster)
{
    if (roster == NULL) return ESP_ERR_INVALID_ARG;
    roster->count = 0;
    cJSON *devices = NULL;
    const esp_err_t result = adar_discover_pixlites(&devices);
    if (result != ESP_OK) return result;
    const cJSON *entry;
    cJSON_ArrayForEach(entry, devices) {
        if (roster->count == PROFILE_MAX_CONTROLLERS) break;
        const char *model = cJSON_GetStringValue(unique_member(entry, "model"));
        const char *ip = cJSON_GetStringValue(unique_member(entry, "ip"));
        const char *mac_text = cJSON_GetStringValue(unique_member(entry, "mac"));
        uint8_t mac[ADAR_MAC_BYTES];
        char display_model[64];
        if (!copy_model(model, display_model) || !ip || !parse_mac(mac_text, mac)) continue;
        profile_controller_t *row = &roster->rows[roster->count++];
        *row = (profile_controller_t){0};
        snprintf(row->mac, sizeof(row->mac), "%02X%02X%02X%02X%02X%02X",
                 (unsigned)mac[0], (unsigned)mac[1], (unsigned)mac[2],
                 (unsigned)mac[3], (unsigned)mac[4], (unsigned)mac[5]);
        snprintf(row->ip, sizeof(row->ip), "%s", ip);
        snprintf(row->model, sizeof(row->model), "%s", display_model);
    }
    cJSON_Delete(devices);
    return ESP_OK;
}

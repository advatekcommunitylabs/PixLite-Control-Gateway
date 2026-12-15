/* SPDX-License-Identifier: MIT */
#include "pixlite_adar.h"
#include "gateway_release.h"
#include "pixlite_gateway_target.h"

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <unistd.h>
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "lwip/igmp.h"
#include "lwip/inet_chksum.h"
#include "lwip/prot/ip.h"
#include "lwip/sockets.h"
#include "lwip/tcpip.h"
#include "lwip/timeouts.h"
#include "lwip/udp.h"
#include "netif/ethernet.h"
#include "nvs.h"

extern "C" {
#include "adar_wire.h"
}

namespace {
// Provisional Community Labs bench identity. Never advertise as a PixLite Mk3.
constexpr uint32_t kGatewayFamily = 0x504c4757;
constexpr uint32_t kOem = 0;
constexpr uint16_t kRosterLimit = 16;
constexpr size_t kRequestLimit = ADAR_REQUEST_BYTES + ADAR_MAX_EXCLUDED * ADAR_MAC_BYTES;
constexpr unsigned kAssistantWindowSeconds = 300;
constexpr int64_t kNetworkReplyRetryUs = 15000000;
constexpr int kTagLimit = 10;
constexpr size_t kTagJsonBytes = 810;
struct Tags {
    uint8_t shared = 0;
    char json[kTagJsonBytes] = "[]";
};
Tags assistant_tags;
// A local nickname is independent of the controller roster and pairing data.
// It must fit the discovery response even with all ten tags enabled.
constexpr size_t kNameBytes = 32;
char gateway_name[kNameBytes] = "PixLite Control Gateway";

bool valid_name(const char *name)
{
    if (!name || !*name || *name == ' ') return false;
    size_t n = 0;
    for (; name[n]; ++n) {
        const unsigned char c = name[n];
        // The response is assembled in the TCP/IP callback without JSON allocation.
        if (n >= kNameBytes - 1 || c < 32 || c > 126 || c == '"' || c == 92) return false;
    }
    return name[n - 1] != ' ';
}
portMUX_TYPE tags_lock = portMUX_INITIALIZER_UNLOCKED;

struct Wired {
    esp_netif_ip_info_t info{};
    uint8_t mac[6]{};
    int index = 0;
    char name[IFNAMSIZ]{};
    bool automatic = false;
};

bool wired_info(Wired &wired)
{
    auto *eth = esp_netif_get_handle_from_ifkey("ETH_DEF");
    esp_netif_dhcp_status_t dhcp;
    if (!eth || !esp_netif_is_netif_up(eth) || esp_netif_get_ip_info(eth, &wired.info) != ESP_OK ||
        !wired.info.ip.addr || esp_netif_get_mac(eth, wired.mac) != ESP_OK ||
        esp_netif_dhcpc_get_status(eth, &dhcp) != ESP_OK ||
        esp_netif_get_netif_impl_name(eth, wired.name) != ESP_OK) return false;
    wired.index = esp_netif_get_netif_impl_index(eth);
    wired.automatic = dhcp != ESP_NETIF_DHCP_STOPPED;
    return wired.index > 0 && wired.index <= UINT8_MAX;
}

// The TCP/IP core owns the listener and delayed response. Polling only passes
// an interface snapshot, so no UDP socket calls can stall the Zigbee loop.
std::atomic<bool> update_pending{false};
std::atomic<bool> listener_ready{false};
Wired requested{};
Wired active{};
udp_pcb *listener = nullptr;
ip_addr_t destination{};
uint16_t reply_port = 0;
bool reply_pending = false;
int64_t next_reply = 0;
std::atomic<unsigned> assistant_until{0};
std::atomic<unsigned> assistant_revision{0};
enum class NetworkJob { Idle, Queued, Complete, Responding };
std::atomic<NetworkJob> network_job{NetworkJob::Idle};
struct {
    adar_network_request_t request;
    Wired before;
    uint32_t destination, sender, received_on;
    uint16_t port;
    uint16_t result;
    unsigned revision;
} change{};

// Owned by the TCP/IP core. A client retry can retrieve its reply after
// a successful write consumes the USB permission, without reapplying it.
decltype(change) completed_change{};
int64_t completed_until = 0;

unsigned elapsed_seconds()
{
    return static_cast<unsigned>(esp_timer_get_time() / 1000000);
}

bool tag_text(const char *value, size_t max, bool required)
{
    if (!value) return false;
    const size_t size = strlen(value);
    if (size > max || (required && !size)) return false;
    for (size_t i = 0; i < size; ++i) {
        const auto byte = static_cast<unsigned char>(value[i]);
        if (byte < 0x20 || byte == 0x7f) return false;
    }
    return !size || (value[0] != ' ' && value[size - 1] != ' ');
}

bool store_tags(const Tags &tags)
{
    nvs_handle_t handle;
    if (nvs_open("pg_assistant", NVS_READWRITE, &handle) != ESP_OK) return false;
    const bool saved = nvs_set_blob(handle, "tags", &tags, sizeof(tags)) == ESP_OK && nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    if (!saved) return false;
    portENTER_CRITICAL(&tags_lock);
    assistant_tags = tags;
    portEXIT_CRITICAL(&tags_lock);
    return true;
}

bool valid_static(const adar_network_request_t &request)
{
    const uint32_t host = ~request.netmask;
    const uint32_t subnet = request.address & request.netmask;
    auto unicast = [](uint32_t ip) { return (ip >> 24) > 0 && (ip >> 24) < 224 && (ip >> 24) != 127; };
    if (!unicast(request.address) || !request.netmask || host < 3 || (host & (host + 1)) ||
        request.address == subnet || request.address == (subnet | host)) return false;
    if ((request.address >> 16) == 0xa9fe && (request.netmask != 0xffff0000 || request.gateway)) return false;
    return !request.gateway || (unicast(request.gateway) && (request.gateway & request.netmask) == subnet &&
        request.gateway != subnet && request.gateway != (subnet | host) && request.gateway != request.address);
}

bool same_network_request(const adar_network_request_t &left, const adar_network_request_t &right)
{
    return left.permanent == right.permanent && left.automatic == right.automatic &&
        left.address == right.address && left.netmask == right.netmask && left.gateway == right.gateway;
}

ip_addr_t ip_address(uint32_t network_order)
{
    ip_addr_t address{};
    ip_addr_set_ip4_u32(&address, network_order);
    return address;
}

void old_subnet_broadcast(netif *iface, const Wired &wired, uint32_t target, uint16_t port,
                          const uint8_t *response)
{
    // DHCP can clear the old address before an ACK is sent. lwIP then treats
    // the old subnet's broadcast address as a host and waits for ARP. Send
    // this one reply as an Ethernet broadcast to the original IPv4 address.
    constexpr uint8_t kUdpHeader = 8, kIpHeader = 20;
    constexpr uint8_t kUdpLength = kUdpHeader + ADAR_NETWORK_RESPONSE_BYTES;
    uint8_t datagram[kUdpLength] = {
        uint8_t(ADAR_PORT >> 8), uint8_t(ADAR_PORT), uint8_t(port >> 8), uint8_t(port),
        0, kUdpLength, 0, 0,
    };
    memcpy(datagram + kUdpHeader, response, ADAR_NETWORK_RESPONSE_BYTES);
    pbuf *wire = pbuf_alloc(PBUF_TRANSPORT, sizeof(datagram), PBUF_RAM);
    if (!wire) return;
    const ip4_addr_t from{wired.info.ip.addr}, to{target};
    if (pbuf_take(wire, datagram, sizeof(datagram)) == ERR_OK) {
        const uint16_t udp_checksum = inet_chksum_pseudo(wire, IP_PROTO_UDP, kUdpLength, &from, &to);
        const uint16_t checksum = udp_checksum ? udp_checksum : UINT16_MAX;
        uint8_t header[kIpHeader] = {0x45, 0, 0, kIpHeader + kUdpLength, 0, 0, 0x40, 0, 1, IP_PROTO_UDP};
        memcpy(header + 12, &from.addr, sizeof(from.addr));
        memcpy(header + 16, &to.addr, sizeof(to.addr));
        const uint16_t ip_checksum = inet_chksum(header, sizeof(header));
        memcpy(header + 10, &ip_checksum, sizeof(ip_checksum));
        if (pbuf_take_at(wire, &checksum, sizeof(checksum), 6) == ERR_OK && !pbuf_add_header(wire, kIpHeader) &&
            pbuf_take_at(wire, header, sizeof(header), 0) == ERR_OK) {
            eth_addr local{};
            memcpy(local.addr, wired.mac, sizeof(local.addr));
            ethernet_output(iface, wire, &local, &ethbroadcast, ETHTYPE_IP);
        }
    }
    pbuf_free(wire);
}

void network_reply(const Wired &wired, uint32_t target, uint16_t port, uint16_t result)
{
    netif *iface = netif_get_by_index(wired.index);
    if (!listener || !iface || !netif_is_link_up(iface)) return;
    uint8_t packet[ADAR_NETWORK_RESPONSE_BYTES];
    const size_t size = adar_encode_network_response(wired.mac, result, packet, sizeof(packet));
    if (!size) return;
    const auto to = ip_address(target);
    if (target == (wired.info.ip.addr | ~wired.info.netmask.addr) && !ip4_addr_isbroadcast(ip_2_ip4(&to), iface)) {
        old_subnet_broadcast(iface, wired, target, port, packet);
        return;
    }
    pbuf *payload = pbuf_alloc(PBUF_TRANSPORT, size, PBUF_RAM);
    if (!payload) return;
    const auto from = ip_address(wired.info.ip.addr);
    // Use the request's transport and the original source address.
    if (pbuf_take(payload, packet, size) == ERR_OK) udp_sendto_if_src(listener, payload, &to, port, iface, &from);
    pbuf_free(payload);
}

void finish_network_change(void *)
{
    if (change.result == ADAR_NETWORK_OK) {
        completed_change = change;
        completed_until = esp_timer_get_time() + kNetworkReplyRetryUs;
    }
    network_reply(change.before, change.destination, change.port, change.result);
    network_job = NetworkJob::Idle;
}

void send_reply(void *)
{
    reply_pending = false;
    netif *iface = netif_get_by_index(active.index);
    if (!listener || !iface || !netif_is_up(iface) || !netif_is_link_up(iface) ||
        netif_ip4_addr(iface)->addr != active.info.ip.addr) return;
    char ip[16], mask[16], gateway[16];
    in_addr value{active.info.ip.addr};
    inet_ntop(AF_INET, &value, ip, sizeof(ip));
    value.s_addr = active.info.netmask.addr;
    inet_ntop(AF_INET, &value, mask, sizeof(mask));
    value.s_addr = active.info.gw.addr;
    inet_ntop(AF_INET, &value, gateway, sizeof(gateway));
    const auto *mac = active.mac;
    // Read only the committed tag list. A disabled checkbox hides all user labels.
    static Tags tags;
    char name[kNameBytes];
    portENTER_CRITICAL(&tags_lock);
    tags = assistant_tags;
    memcpy(name, gateway_name, sizeof(name));
    portEXIT_CRITICAL(&tags_lock);
    static char json[ADAR_MAX_RESPONSE_BYTES - ADAR_HEADER_BYTES];
    const int length = snprintf(json, sizeof(json),
        "{\"prodFamily\":%lu,\"oem\":%lu,\"macAddr\":\"%02X%02X%02X%02X%02X%02X\","
        "\"ipMode\":\"%s\",\"ipAddr\":\"%s\",\"netmask\":\"%s\",\"gateway\":\"%s\","
        "\"prodName\":\"SONOFF Dongle-M MG24\",\"prodFamilyName\":\"PixLite Control Gateway\","
        "\"fwCheckBit\":0,\"inEmergRecovery\":false,\"hasWebIf\":false,\"authReqd\":%s,"
        "\"apiVer\":[],\"fwVer\":\"%s\",\"nickname\":\"%s\",\"usrTags\":%s}",
        static_cast<unsigned long>(kGatewayFamily), static_cast<unsigned long>(kOem),
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5],
        active.automatic ? "DHCP/AutoIP" : "Static", ip, mask, gateway,
        pg_sonoff_assistant_seconds() ? "false" : "true", PIXLITE_GATEWAY_VERSION, name, tags.shared ? tags.json : "[]");
    static uint8_t packet[ADAR_HEADER_BYTES + sizeof(json)];
    if (length <= 0 || size_t(length) >= sizeof(json)) return;
    const size_t size = adar_encode_response(reinterpret_cast<const uint8_t *>(json), length, packet, sizeof(packet));
    pbuf *payload = pbuf_alloc(PBUF_TRANSPORT, size, PBUF_RAM);
    if (!payload) return;
    const auto source = ip_address(active.info.ip.addr);
    if (pbuf_take(payload, packet, size) == ERR_OK)
        udp_sendto_if_src(listener, payload, &destination, reply_port, iface, &source);
    pbuf_free(payload);
}

void receive(void *, udp_pcb *, pbuf *payload, const ip_addr_t *source, uint16_t port)
{
    static uint8_t packet[kRequestLimit];
    const uint32_t received_on = ip4_addr_get_u32(ip_2_ip4(ip_current_dest_addr()));
    const uint32_t mask = active.info.netmask.addr;
    const uint32_t directed = active.info.ip.addr | ~mask;
    const uint32_t reply = received_on == htonl(ADAR_DEVICE_GROUP) ? htonl(ADAR_CLIENT_GROUP) :
        received_on == UINT32_MAX || (mask && directed != active.info.ip.addr && received_on == directed) ? received_on : 0;
    const int64_t now = esp_timer_get_time();
    const uint32_t sender = IP_IS_V4(source) ? ip4_addr_get_u32(ip_2_ip4(source)) : 0;
    const bool direct_peer = mask && (sender & mask) == (active.info.ip.addr & mask) &&
        sender != active.info.ip.addr && sender != directed && sender != (sender & mask);
    const bool retry_peer = now < completed_until && completed_change.sender == sender && completed_change.port == port &&
        completed_change.received_on == received_on && completed_change.before.index == active.index;
    if (port && sender && (direct_peer || retry_peer) && payload->tot_len <= sizeof(packet) &&
        pbuf_copy_partial(payload, packet, payload->tot_len, 0) == payload->tot_len) {
        adar_request_t discovery;
        if (adar_network_request_targets(packet, payload->tot_len, active.mac)) {
            adar_network_request_t network;
            const bool decoded = adar_decode_network_request(packet, payload->tot_len, &network);
            const uint32_t response = reply ? reply : received_on == active.info.ip.addr ? sender : 0;
            const unsigned revision = assistant_revision;
            if (decoded && retry_peer && revision == completed_change.revision &&
                same_network_request(network, completed_change.request)) {
                network_reply(completed_change.before, completed_change.destination, port, completed_change.result);
            } else if (direct_peer && response) {
                const bool busy = network_job != NetworkJob::Idle;
                if (busy && decoded && change.sender == sender && change.port == port && change.received_on == received_on &&
                    same_network_request(network, change.request)) {
                    // The original job will send the result to this socket.
                } else if (!pg_sonoff_assistant_seconds() || busy) {
                    network_reply(active, response, port, ADAR_NETWORK_NOT_AUTHORISED);
                } else if (!decoded || (!network.automatic && !valid_static(network))) {
                    network_reply(active, response, port, ADAR_NETWORK_NOT_VALID);
                } else if (!network.permanent) {
                    network_reply(active, response, port, ADAR_NETWORK_NOT_AUTHORISED);
                } else {
                    change = {network, active, response, sender, received_on, port, ADAR_NETWORK_NOT_AUTHORISED, revision};
                    network_job = NetworkJob::Queued;
                }
            }
        } else if (direct_peer && reply && !reply_pending && now >= next_reply &&
            adar_decode_request(packet, payload->tot_len, &discovery) &&
            adar_matches_request(&discovery, kGatewayFamily, kOem, active.mac)) {
            destination = ip_address(reply);
            reply_port = port;
            reply_pending = true;
            next_reply = now + 100000;
            sys_timeout(esp_random() % 51, send_reply, nullptr);
        }
    }
    pbuf_free(payload);
}

void configure_listener(void *)
{
    if (listener) {
        sys_untimeout(send_reply, nullptr);
        reply_pending = false;
        const ip4_addr_t group{htonl(ADAR_DEVICE_GROUP)};
        if (netif *eth = netif_get_by_index(active.index)) igmp_leavegroup_netif(eth, &group);
        udp_remove(listener);
        listener = nullptr;
    }
    active = requested;
    netif *eth = netif_get_by_index(active.index);
    if (active.index && eth && netif_is_up(eth) && netif_is_link_up(eth)) {
        listener = udp_new_ip_type(IPADDR_TYPE_V4);
        if (listener) {
            const ip4_addr_t group{htonl(ADAR_DEVICE_GROUP)};
            udp_bind_netif(listener, eth);
            ip_set_option(listener, SOF_BROADCAST);
            listener->mcast_ttl = 1;
            if (udp_bind(listener, IP4_ADDR_ANY, ADAR_PORT) == ERR_OK && igmp_joingroup_netif(eth, &group) == ERR_OK) {
                udp_recv(listener, receive, nullptr);
            } else {
                udp_remove(listener);
                listener = nullptr;
            }
        }
    }
    listener_ready = listener != nullptr;
    update_pending.store(false);
}

bool open_scanner(int fd, const Wired &wired)
{
    ifreq device{};
    memcpy(device.ifr_name, wired.name, sizeof(device.ifr_name));
    sockaddr_in local{};
    local.sin_family = AF_INET;
    const in_addr outgoing{wired.info.ip.addr};
    const ip_mreq group{{htonl(ADAR_CLIENT_GROUP)}, outgoing};
    const timeval timeout{0, 50000};
    const uint8_t ttl = 1;
    const int enabled = 1;
    return setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, &device, sizeof(device)) == 0 &&
        bind(fd, reinterpret_cast<const sockaddr *>(&local), sizeof(local)) == 0 &&
        setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, &outgoing, sizeof(outgoing)) == 0 &&
        setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &group, sizeof(group)) == 0 &&
        setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl)) == 0 &&
        setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) == 0 &&
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0;
}

void collect(uint8_t *packet, size_t count, const sockaddr_in &sender, adar_request_t &request, cJSON *devices)
{
    const uint8_t *body;
    size_t length;
    if (!adar_response_payload(packet, count, &body, &length) || memchr(body, 0, length)) return;
    // Bound nesting before letting the JSON parser handle traffic from the LAN.
    unsigned depth = 0;
    bool quoted = false;
    for (size_t i = 0; i < length; i++) {
        if (quoted && body[i] == '\\') ++i;
        else if (body[i] == '"') quoted = !quoted;
        else if (!quoted && (body[i] == '{' || body[i] == '[') && ++depth > 6) return;
        else if (!quoted && (body[i] == '}' || body[i] == ']') && depth-- == 0) return;
    }
    if (quoted || depth) return;
    packet[count] = 0;
    if (strstr(reinterpret_cast<const char *>(body), "\\u0000")) return;
    cJSON *reply = cJSON_ParseWithLengthOpts(reinterpret_cast<const char *>(body), length + 1, nullptr, true);
    if (!reply) return;
    const auto *family = cJSON_GetObjectItemCaseSensitive(reply, "prodFamily");
    const auto *apis = cJSON_GetObjectItemCaseSensitive(reply, "apiVer");
    const auto *mac = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(reply, "macAddr"));
    const auto *model = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(reply, "prodName"));
    const auto *nickname = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(reply, "nickname"));
    const auto *ip = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(reply, "ipAddr"));
    in_addr address{};
    uint8_t bytes[ADAR_MAC_BYTES]{};
    if (cJSON_IsNumber(family) && family->valuedouble == ADAR_PIXLITE_MK3_FAMILY &&
        (!cJSON_IsArray(apis) || cJSON_GetArraySize(apis)) &&
        !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(reply, "inEmergRecovery")) && model && *model && strlen(model) < 64 &&
        ip && inet_pton(AF_INET, ip, &address) == 1 && address.s_addr == sender.sin_addr.s_addr &&
        mac && strlen(mac) == 12 && strspn(mac, "0123456789abcdefABCDEF") == 12) {
        for (size_t i = 0; i < sizeof(bytes); i++) {
            const char pair[] = {mac[i * 2], mac[i * 2 + 1], 0};
            bytes[i] = strtoul(pair, nullptr, 16);
        }
        if (!(bytes[0] & 1) && strspn(mac, "0") != 12 && adar_matches_request(&request, ADAR_PIXLITE_MK3_FAMILY, 0, bytes)) {
            auto *entry = cJSON_CreateObject();
            const char *name = nickname && *nickname && strlen(nickname) < 64 ? nickname : model;
            if (entry && cJSON_AddStringToObject(entry, "ip", ip) && cJSON_AddStringToObject(entry, "mac", mac) &&
                cJSON_AddStringToObject(entry, "name", name) && cJSON_AddItemToArray(devices, entry)) {
                memcpy(request.excluded[request.excluded_count++], bytes, sizeof(bytes));
            } else cJSON_Delete(entry);
        }
    }
    cJSON_Delete(reply);
}
} // namespace

// Both of these functions are called only on the Tasmota main loop.
// Discovery on the TCP/IP task takes its own snapshot under tags_lock.
void pg_sonoff_copy_name(char (&out)[32])
{
    portENTER_CRITICAL(&tags_lock);
    memcpy(out, gateway_name, sizeof(out));
    portEXIT_CRITICAL(&tags_lock);
}

const char *pg_sonoff_name() { return gateway_name; }

bool pg_sonoff_set_name(const char *name)
{
    if (!valid_name(name)) return false;
    if (!strcmp(name, gateway_name)) return true;
    nvs_handle_t handle;
    if (nvs_open("pg_assistant", NVS_READWRITE, &handle) != ESP_OK) return false;
    char checked[kNameBytes] = {};
    size_t size = sizeof(checked);
    const bool saved = nvs_set_str(handle, "nickname", name) == ESP_OK && nvs_commit(handle) == ESP_OK &&
        nvs_get_str(handle, "nickname", checked, &size) == ESP_OK && !strcmp(checked, name);
    nvs_close(handle);
    if (!saved) return false;
    portENTER_CRITICAL(&tags_lock);
    memcpy(gateway_name, checked, sizeof(checked));
    portEXIT_CRITICAL(&tags_lock);
    return true;
}

void pg_sonoff_adar_init()
{
    nvs_handle_t handle;
    if (nvs_open("pg_assistant", NVS_READONLY, &handle) == ESP_OK) {
        char stored[kNameBytes] = {};
        size_t bytes = sizeof(stored);
        if (nvs_get_str(handle, "nickname", stored, &bytes) == ESP_OK && valid_name(stored))
            memcpy(gateway_name, stored, sizeof(stored));
        Tags tags;
        size_t size = sizeof(tags);
        if (nvs_get_blob(handle, "tags", &tags, &size) == ESP_OK && size == sizeof(tags) &&
            tags.shared <= 1 && memchr(tags.json, 0, sizeof(tags.json))) {
            cJSON *list = cJSON_ParseWithOpts(tags.json, nullptr, true);
            if (cJSON_IsArray(list) && cJSON_GetArraySize(list) <= kTagLimit) assistant_tags = tags;
            cJSON_Delete(list);
        }
        nvs_close(handle);
    }
}

unsigned pg_sonoff_assistant_seconds()
{
    const unsigned now = elapsed_seconds();
    const unsigned until = assistant_until;
    return until > now ? until - now : 0;
}

bool pg_sonoff_assistant_enable(bool enabled)
{
    Wired wired;
    if (enabled && (!listener_ready || !wired_info(wired))) return false;
    // This permission is deliberately RAM-only. A reboot always closes it.
    assistant_until = 0;
    ++assistant_revision;
    assistant_until = enabled ? elapsed_seconds() + kAssistantWindowSeconds : 0;
    return true;
}

bool pg_sonoff_assistant_tags_share(bool enabled)
{
    if (enabled == bool(assistant_tags.shared)) return true;
    Tags updated = assistant_tags;
    updated.shared = enabled;
    return store_tags(updated);
}

bool pg_sonoff_assistant_tag_edit(const char *command)
{
    // cJSON's string interface cannot represent embedded NULs. The serial
    // path receives ASCII and escapes; refuse NUL escapes before parsing.
    if (strstr(command, "\\u0000")) return false;
    cJSON *edit = cJSON_ParseWithOpts(command, nullptr, true);
    const auto *position = cJSON_GetObjectItemCaseSensitive(edit, "index");
    const auto *name_item = cJSON_GetObjectItemCaseSensitive(edit, "name");
    const auto *type_item = cJSON_GetObjectItemCaseSensitive(edit, "type");
    const char *name = cJSON_GetStringValue(name_item);
    const char *type = type_item ? cJSON_GetStringValue(type_item) : "";
    const int index = position ? position->valueint : -1;
    Tags updated = assistant_tags;
    cJSON *list = cJSON_ParseWithOpts(updated.json, nullptr, true);
    const int count = cJSON_GetArraySize(list);
    bool edited = false;
    if (cJSON_IsObject(edit) && list && cJSON_IsNumber(position) && index == position->valuedouble &&
        index >= 0 && index <= count && index < kTagLimit) {
        if (!name_item && index < count) {
            cJSON_DeleteItemFromArray(list, index);
            edited = true;
        } else if (tag_text(name, 31, true) && tag_text(type, 15, false) &&
                   strcasecmp(type, "System") && strcasecmp(type, "No type")) {
            bool duplicate = false;
            for (int i = 0; i < count; ++i) {
                if (i == index) continue;
                const auto *tag = cJSON_GetArrayItem(list, i);
                const char *other_name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(tag, "name"));
                const char *other_type = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(tag, "type"));
                if (other_name && !strcmp(name, other_name) && !strcmp(type, other_type ? other_type : "")) duplicate = true;
            }
            cJSON *tag = duplicate ? nullptr : cJSON_CreateObject();
            if (tag && cJSON_AddStringToObject(tag, "name", name) && (!*type || cJSON_AddStringToObject(tag, "type", type))) {
                edited = index == count ? cJSON_AddItemToArray(list, tag) : cJSON_ReplaceItemInArray(list, index, tag);
            }
            if (!edited) cJSON_Delete(tag);
        }
    }
    memset(updated.json, 0, sizeof(updated.json));
    const bool saved = edited && cJSON_PrintPreallocated(list, updated.json, sizeof(updated.json), false) && store_tags(updated);
    cJSON_Delete(list);
    cJSON_Delete(edit);
    return saved;
}

void pg_sonoff_assistant_tags_read(char *output, size_t capacity)
{
    snprintf(output, capacity, "{\"shared\":%s,\"tags\":%s}", assistant_tags.shared ? "true" : "false", assistant_tags.json);
}

void pg_sonoff_adar_poll()
{
    if (network_job == NetworkJob::Queued) {
        Wired wired;
        if (pg_sonoff_assistant_seconds() && change.revision == assistant_revision && wired_info(wired) && wired.index == change.before.index &&
            wired.info.ip.addr == change.before.info.ip.addr && wired.info.netmask.addr == change.before.info.netmask.addr) {
            const auto &request = change.request;
            if (pg_sonoff_apply_assistant_network(htonl(request.address), htonl(request.netmask), htonl(request.gateway))) {
                change.result = ADAR_NETWORK_OK;
                // One successful change consumes the permission, even if the reply is lost.
                assistant_until = 0;
            }
        }
        network_job = NetworkJob::Complete;
    }
    if (network_job == NetworkJob::Complete) {
        // Schedule the response before rebinding discovery to a new interface snapshot.
        network_job = NetworkJob::Responding;
        if (tcpip_try_callback(finish_network_change, nullptr) != ERR_OK) network_job = NetworkJob::Complete;
        return;
    }
    if (network_job == NetworkJob::Responding) return;
    static int64_t next = 0;
    const int64_t now = esp_timer_get_time();
    if (now < next || update_pending.load()) return;
    next = now + 500000;
    Wired wired{};
    if (!wired_info(wired)) wired = {};
    if (wired.index == requested.index && wired.info.ip.addr == requested.info.ip.addr &&
        wired.info.netmask.addr == requested.info.netmask.addr && wired.info.gw.addr == requested.info.gw.addr &&
        wired.automatic == requested.automatic && memcmp(wired.mac, requested.mac, sizeof(wired.mac)) == 0 &&
        (!wired.index || listener_ready)) return;
    requested = wired;
    update_pending.store(true);
    if (tcpip_try_callback(configure_listener, nullptr) != ERR_OK) update_pending.store(false);
}

cJSON *pg_sonoff_discover()
{
    Wired wired{};
    if (!wired_info(wired)) return nullptr;
    const int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) return nullptr;
    cJSON *roster = open_scanner(fd, wired) ? cJSON_CreateArray() : nullptr;
    adar_request_t request{};
    request.family = ADAR_PIXLITE_MK3_FAMILY;
    request.oem = ADAR_WILDCARD;
    memset(request.last_mac, 255, sizeof(request.last_mac));
    memcpy(request.excluded[request.excluded_count++], wired.mac, sizeof(wired.mac));
    uint8_t packet[ADAR_MAX_RESPONSE_BYTES + 2];
    for (unsigned cycle = 0; roster && cycle < 3 && request.excluded_count <= kRosterLimit; cycle++) {
        sockaddr_in target{};
        target.sin_family = AF_INET;
        target.sin_port = htons(ADAR_PORT);
        target.sin_addr.s_addr = cycle == 2 ? UINT32_MAX : htonl(ADAR_DEVICE_GROUP);
        const size_t size = adar_encode_request(&request, packet, sizeof(packet));
        if (!size || sendto(fd, packet, size, 0, reinterpret_cast<const sockaddr *>(&target), sizeof(target)) != ssize_t(size)) {
            cJSON_Delete(roster);
            roster = nullptr;
            break;
        }
        const int64_t deadline = esp_timer_get_time() + 400000;
        while (request.excluded_count <= kRosterLimit && esp_timer_get_time() < deadline) {
            sockaddr_in sender{};
            socklen_t from = sizeof(sender);
            const int count = recvfrom(fd, packet, sizeof(packet) - 1, 0, reinterpret_cast<sockaddr *>(&sender), &from);
            if (count > 0 && from == sizeof(sender) && sender.sin_family == AF_INET &&
                (sender.sin_addr.s_addr & wired.info.netmask.addr) == (wired.info.ip.addr & wired.info.netmask.addr))
                collect(packet, count, sender, request, roster);
            else if (count < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                cJSON_Delete(roster);
                roster = nullptr;
                break;
            }
        }
    }
    close(fd);
    return roster;
}

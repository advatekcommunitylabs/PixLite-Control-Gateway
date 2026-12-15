#include "adar_responder.h"
#include "adar_control.h"
#include "profile_auth.h"
#include "panel_profile.h"
#include "gateway_release.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "board_ethernet_ch390.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

enum { REQUEST_LIMIT = ADAR_REQUEST_BYTES + ADAR_MAX_EXCLUDED * ADAR_MAC_BYTES };
static adar_panel_identity_t allocation;
static bool web_service_ready;
static bool started;
static int64_t next_network_request;
static struct {
    uint8_t request[32]; size_t length;
    uint32_t ticket, epoch, revision, generation, destination, observation;
    uint16_t port, result;
    int64_t completed_us;
    bool resolved, send;
} pending;

static bool enabled_policy(adar_policy_t *policy)
{
    if (allocation.a4s_compatibility) return adar_policy_read(policy) && policy->enabled;
    *policy = (adar_policy_t){.enabled = true, .name = "Advatek Touch Panel"};
    return true;
}

static void network_ack(int fd, const adar_panel_interface_t *panel, const adar_policy_t *policy)
{
    if (!pending.ticket || !pending.send) return;
    adar_policy_t current;
    if (!enabled_policy(&current)) return;
    const bool revoked = pending.epoch != current.epoch || pending.epoch != policy->epoch ||
        pending.generation != profile_auth_generation() || pending.revision != panel_profile_revision();
    if (!pending.resolved) {
        if (revoked) pending.result = 2;
        else if (!adar_control_result(pending.ticket, &pending.result)) return;
        pending.resolved = true;
        pending.completed_us = esp_timer_get_time();
        pending.observation = panel_ethernet_observe().version;
    }
    if (revoked || pending.observation != panel_ethernet_observe().version) pending.result = 2;
    uint8_t response[20];
    const size_t length = adar_encode_network_response(panel->mac, pending.result, response, sizeof(response));
    const struct sockaddr_in destination = {.sin_family = AF_INET, .sin_port = pending.port,
        .sin_addr.s_addr = htonl(pending.destination)};
    /* The result is recorded before sending. A send error never repeats a
     * network operation; a duplicate request can ask for the same result. */
    (void)sendto(fd, response, length, MSG_DONTWAIT, (const struct sockaddr *)&destination, sizeof(destination));
    pending.send = false;
}

static bool network_request(const uint8_t *bytes, size_t length, const adar_panel_interface_t *panel,
                             uint32_t received_on, const struct sockaddr_in *sender,
                             const adar_policy_t *policy, int fd)
{
    if (!allocation.a4s_compatibility || !adar_network_request_targets(bytes, length, panel->mac)) return false;
    adar_policy_t current_policy;
    if (!enabled_policy(&current_policy) || current_policy.epoch != policy->epoch) return true;
    const int64_t now = esp_timer_get_time();
    if (now < next_network_request) return true;
    next_network_request = now + 100000;
    const uint32_t broadcast = panel->address | ~panel->netmask;
    uint32_t destination = received_on == ADAR_DEVICE_GROUP ? ADAR_CLIENT_GROUP :
        received_on == UINT32_MAX || received_on == broadcast ? received_on :
        received_on == panel->address ? ntohl(sender->sin_addr.s_addr) : 0;
    if (!destination) return true;
    adar_network_request_t request;
    uint16_t refusal = 1;
    if (adar_decode_network_request(bytes, length, &request)) {
        refusal = 2;
        if (pending.ticket && pending.resolved && esp_timer_get_time() - pending.completed_us >= 60000000) pending.ticket = 0;
        if (pending.ticket && length == pending.length && !memcmp(bytes, pending.request, length)) {
            pending.port = sender->sin_port; pending.destination = destination; pending.send = true;
            network_ack(fd, panel, policy);
            return true;
        }
        panel_network_settings_t settings = {.automatic = request.automatic, .address = request.address,
            .mask = request.netmask, .gateway = request.gateway};
        uint32_t ticket;
        const unsigned generation = profile_auth_generation();
        const uint32_t revision = panel_profile_revision();
        if ((!pending.ticket || pending.resolved) && request.permanent && panel_network_valid(&settings) &&
            adar_control_offer(&settings, generation, revision, (uint64_t)esp_timer_get_time() / 1000, &ticket)) {
            memcpy(pending.request, bytes, length); pending.length = length;
            pending.ticket = ticket; pending.epoch = policy->epoch; pending.generation = generation;
            pending.revision = revision; pending.destination = destination; pending.port = sender->sin_port;
            pending.resolved = false; pending.send = true;
            return true;
        }
        if (!panel_network_valid(&settings)) refusal = 1;
    }
    uint8_t response[20];
    const size_t count = adar_encode_network_response(panel->mac, refusal, response, sizeof(response));
    const struct sockaddr_in reply = {.sin_family = AF_INET, .sin_port = sender->sin_port,
        .sin_addr.s_addr = htonl(destination)};
    (void)sendto(fd, response, count, MSG_DONTWAIT, (const struct sockaddr *)&reply, sizeof(reply));
    return true;
}

/* The signed OTA sequence still controls upgrade eligibility. */
static const char firmware_version[] = PIXLITE_GATEWAY_VERSION;

static bool wired_info(esp_netif_t *interface, esp_netif_ip_info_t *info)
{
    return board_ethernet_ch390_link_up() && esp_netif_get_ip_info(interface, info) == ESP_OK &&
        info->ip.addr != 0;
}

static bool same_info(const esp_netif_ip_info_t *left, const esp_netif_ip_info_t *right)
{
    return left->ip.addr == right->ip.addr && left->netmask.addr == right->netmask.addr &&
        left->gw.addr == right->gw.addr;
}

static int open_listener(esp_netif_t *interface, const esp_netif_ip_info_t *info)
{
    struct ifreq device = {0};
    if (esp_netif_get_netif_impl_name(interface, device.ifr_name) != ESP_OK) return -1;
    const int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) return -1;
    const int enabled = 1;
    const uint8_t ttl = 1;
    const struct timeval timeout = {.tv_usec = 250000};
    const struct sockaddr_in local = {.sin_family = AF_INET, .sin_port = htons(ADAR_PORT)};
    const struct ip_mreq membership = {
        .imr_multiaddr.s_addr = htonl(ADAR_DEVICE_GROUP), .imr_interface.s_addr = info->ip.addr,
    };
    if (setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, &device, sizeof(device)) == 0 &&
        bind(fd, (const struct sockaddr *)&local, sizeof(local)) == 0 &&
        setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &membership, sizeof(membership)) == 0 &&
        setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, &membership.imr_interface, sizeof(membership.imr_interface)) == 0 &&
        setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl)) == 0 &&
        setsockopt(fd, IPPROTO_IP, IP_PKTINFO, &enabled, sizeof(enabled)) == 0 &&
        setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) == 0 &&
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0) return fd;
    close(fd);
    return -1;
}

static uint32_t incoming_address(struct msghdr *message, unsigned index)
{
    if ((message->msg_flags & (MSG_TRUNC | MSG_CTRUNC)) != 0) return 0;
    for (struct cmsghdr *item = CMSG_FIRSTHDR(message); item != NULL; item = CMSG_NXTHDR(message, item)) {
        if (item->cmsg_level == IPPROTO_IP && item->cmsg_type == IP_PKTINFO &&
            item->cmsg_len == CMSG_LEN(sizeof(struct in_pktinfo))) {
            struct in_pktinfo details;
            memcpy(&details, CMSG_DATA(item), sizeof(details));
            if (details.ipi_ifindex == index) return ntohl(details.ipi_addr.s_addr);
        }
    }
    return 0;
}

static void listen_on(esp_netif_t *interface, const esp_netif_ip_info_t *info, int fd)
{
    const int index = esp_netif_get_netif_impl_index(interface);
    esp_netif_dhcp_status_t dhcp;
    adar_panel_interface_t panel = {
        .address = ntohl(info->ip.addr), .netmask = ntohl(info->netmask.addr),
        .gateway = ntohl(info->gw.addr), .version = firmware_version,
        .nickname = "Advatek Touch Panel", .web_ready = web_service_ready,
    };
    if (index <= 0 || esp_netif_get_mac(interface, panel.mac) != ESP_OK ||
        esp_netif_dhcpc_get_status(interface, &dhcp) != ESP_OK) return;
    panel.automatic_ip = dhcp != ESP_NETIF_DHCP_STOPPED;

    uint8_t request[REQUEST_LIMIT + 1];
    uint8_t response[ADAR_MAX_RESPONSE_BYTES];
    int64_t next_reply = 0;
    esp_netif_ip_info_t current;
    adar_policy_t policy;
    while (enabled_policy(&policy) && wired_info(interface, &current) && same_info(info, &current)) {
        panel.nickname = policy.name;
        if (esp_netif_dhcpc_get_status(interface, &dhcp) != ESP_OK) break;
        panel.automatic_ip = dhcp != ESP_NETIF_DHCP_STOPPED;
        network_ack(fd, &panel, &policy);
        struct sockaddr_in sender = {0};
        struct iovec data = {.iov_base = request, .iov_len = sizeof(request)};
        union {
            struct cmsghdr alignment;
            unsigned char bytes[CMSG_SPACE(sizeof(struct in_pktinfo))];
        } control;
        struct msghdr message = {
            .msg_name = &sender, .msg_namelen = sizeof(sender), .msg_iov = &data,
            .msg_iovlen = 1, .msg_control = control.bytes, .msg_controllen = sizeof(control.bytes),
        };
        const ssize_t length = recvmsg(fd, &message, 0);
        if (length < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) break;
            continue;
        }
        const uint32_t from = ntohl(sender.sin_addr.s_addr) >> 24;
        if (length <= REQUEST_LIMIT && sender.sin_family == AF_INET && sender.sin_port != 0 &&
            from != 0 && from != 127 && from < 224 && length >= 0) {
            const uint32_t received_on = incoming_address(&message, (unsigned)index);
            if (network_request(request, (size_t)length, &panel, received_on, &sender, &policy, fd)) { vTaskDelay(1); continue; }
            if (esp_timer_get_time() < next_reply) { vTaskDelay(1); continue; }
            uint32_t destination;
            const size_t bytes = adar_panel_reply(&allocation, &panel, incoming_address(&message, (unsigned)index),
                                                  request, (size_t)length, response, sizeof(response), &destination);
            if (bytes != 0) {
                const TickType_t delay = pdMS_TO_TICKS(esp_random() % 51);
                if (delay != 0) vTaskDelay(delay);
                adar_policy_t latest;
                if (!enabled_policy(&latest) || latest.epoch != policy.epoch ||
                    !wired_info(interface, &current) || !same_info(info, &current)) break;
                const struct sockaddr_in reply = {
                    .sin_family = AF_INET, .sin_port = sender.sin_port, .sin_addr.s_addr = htonl(destination),
                };
                (void)sendto(fd, response, bytes, MSG_DONTWAIT, (const struct sockaddr *)&reply, sizeof(reply));
                next_reply = esp_timer_get_time() + 100000;
            }
        }
        vTaskDelay(1);
    }
}

static void responder_task(void *context)
{
    esp_netif_t *interface = context;
    for (;;) {
        esp_netif_ip_info_t info;
        adar_policy_t policy;
        if (enabled_policy(&policy) && wired_info(interface, &info)) {
            const int fd = open_listener(interface, &info);
            if (fd >= 0) {
                listen_on(interface, &info, fd);
                close(fd);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

esp_err_t adar_responder_start(const adar_panel_identity_t *identity, bool web_ready)
{
    if (!adar_panel_identity_valid(identity)) return ESP_ERR_INVALID_ARG;
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    if (started || interface == NULL) return ESP_ERR_INVALID_STATE;
    allocation = *identity;
    web_service_ready = web_ready;
    if (xTaskCreate(responder_task, "adar-responder", 5120, interface, 3, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    started = true;
    return ESP_OK;
}

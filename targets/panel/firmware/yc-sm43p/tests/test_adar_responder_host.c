#include "adar-socket-host.h"
#include <setjmp.h>
#include "../main/adar_control.h"

enum { SO_BINDTODEVICE = 7, IP_PKTINFO = 8, MSG_DONTWAIT = 1, MSG_TRUNC = 2, MSG_CTRUNC = 4,
       ESP_NETIF_DHCP_STOPPED = 1, pdPASS = 1 };
typedef unsigned TickType_t;
typedef int esp_netif_dhcp_status_t;
struct ifreq { char ifr_name[8]; };
struct iovec { void *iov_base; size_t iov_len; };
struct cmsghdr { size_t cmsg_len; int cmsg_level, cmsg_type; };
struct in_pktinfo { unsigned ipi_ifindex; struct in_addr ipi_addr; };
struct msghdr { void *msg_name; socklen_t msg_namelen; struct iovec *msg_iov; size_t msg_iovlen;
    void *msg_control; size_t msg_controllen; int msg_flags; };
#define CMSG_LEN(n) (sizeof(struct cmsghdr) + (n))
#define CMSG_SPACE(n) CMSG_LEN(n)
#define CMSG_DATA(c) ((unsigned char *)(c) + sizeof(struct cmsghdr))
#define CMSG_FIRSTHDR(m) ((m)->msg_controllen >= sizeof(struct cmsghdr) ? (struct cmsghdr *)(m)->msg_control : NULL)
#define CMSG_NXTHDR(m,c) NULL
#define pdMS_TO_TICKS(ms) (ms)

static uint32_t host32(uint32_t value)
{ return value >> 24 | (value >> 8 & 0xff00) | (value << 8 & 0xff0000) | value << 24; }
static esp_err_t esp_netif_get_netif_impl_name(esp_netif_t *netif, char *name)
{ assert(netif == &interface); strcpy(name, "en0"); return ESP_OK; }
static int esp_netif_get_netif_impl_index(esp_netif_t *netif) { assert(netif == &interface); return 7; }
static esp_err_t esp_netif_dhcpc_get_status(esp_netif_t *netif, esp_netif_dhcp_status_t *status)
{ assert(netif == &interface); *status = ESP_NETIF_DHCP_STOPPED; return ESP_OK; }
static int responder_bind(int fd, const struct sockaddr *address, socklen_t size)
{ const struct sockaddr_in *local = (const struct sockaddr_in *)address; assert(fd == 5 && size == sizeof(*local) && local->sin_port == host16(49151)); return 0; }
static int responder_option(int fd, int level, int option, const void *value, socklen_t size)
{
    if (option == SO_BINDTODEVICE) { assert(level == SOL_SOCKET && size == sizeof(struct ifreq) && !strcmp(((const struct ifreq *)value)->ifr_name, "en0")); return 0; }
    if (option == IP_PKTINFO) { assert(level == IPPROTO_IP && size == sizeof(int) && *(const int *)value == 1); return 0; }
    if (option == IP_ADD_MEMBERSHIP) {
        const struct ip_mreq *member = value; struct in_addr group;
        assert(parse_ip(AF_INET, "239.255.251.1", &group));
        assert(level == IPPROTO_IP && size == sizeof(*member) && member->imr_interface.s_addr == info.ip.addr && member->imr_multiaddr.s_addr == group.s_addr);
        return 0;
    }
    if (option == SO_RCVTIMEO) {
        const struct timeval *timeout = value;
        assert(level == SOL_SOCKET && size == sizeof(*timeout) && !timeout->tv_sec && timeout->tv_usec == 250000);
        return 0;
    }
    return held_option(fd, level, option, value, size);
}
static unsigned acknowledgements, offers;
static uint8_t last_ack[20]; static struct sockaddr_in last_destination;
static intptr_t responder_send(int fd, const void *bytes, size_t size, int flags, const struct sockaddr *address, socklen_t length)
{ assert(fd == 5 && size == sizeof(last_ack) && flags == MSG_DONTWAIT && length == sizeof(last_destination));
  memcpy(last_ack, bytes, size); last_destination = *(const struct sockaddr_in *)address; ++acknowledgements; return size; }
static adar_policy_t fixture_policy = {.enabled = true, .name = "Lobby panel", .epoch = 2};
static bool policy_available = true, completed;
static uint16_t result;
static adar_command_t offered;
bool adar_policy_read(adar_policy_t *policy) { *policy = fixture_policy; return policy_available; }
unsigned profile_auth_generation(void) { return 3; }
uint32_t panel_profile_revision(void) { return 7; }
bool adar_control_offer(const panel_network_settings_t *settings, unsigned generation, uint32_t revision, uint64_t now, uint32_t *ticket)
{ offered = (adar_command_t){.settings = *settings, .generation = generation, .revision = revision, .offered_ms = now};
  *ticket = ++offers; return true; }
bool adar_control_result(uint32_t ticket, uint16_t *value)
{ assert(ticket == offers); *value = result; return completed; }

static jmp_buf stop;
static unsigned outer_delays, stop_after = 1, receive_cycles;
static bool rebind;
static uint32_t esp_random(void) { return 17; }
static void vTaskDelay(unsigned ms)
{ clock_us += (int64_t)ms * 1000; if (ms == 250 && ++outer_delays == stop_after) longjmp(stop, 1); }
static intptr_t responder_receive(int fd, struct msghdr *message, int flags)
{ assert(fd == 5 && flags == 0 && message->msg_iovlen == 1); ++receive_cycles;
  if (rebind && receive_cycles == 1) assert(parse_ip(AF_INET, "192.0.2.55", &info.ip));
  else fixture_policy.enabled = false;
  errno = EAGAIN; return -1; }
static void (*task)(void *); static void *task_context;
static int xTaskCreate(void (*function)(void *), const char *name, unsigned stack, void *context, unsigned priority, void *handle)
{ assert(!strcmp(name, "adar-responder") && stack == 5120 && priority == 3 && !handle); task = function; task_context = context; return pdPASS; }

#undef bind
#undef setsockopt
#undef sendto
#define bind responder_bind
#define setsockopt responder_option
#define sendto responder_send
#define recvmsg responder_receive
#define ntohl host32
#define htonl host32
#define ADVATEK_OTA_RELEASE 53
#include "../main/adar_responder.c"

int main(void)
{
    link = true; assert(parse_ip(AF_INET, "192.0.2.10", &info.ip));
    assert(parse_ip(AF_INET, "255.255.255.0", &info.netmask));
    const adar_panel_identity_t identity = {.family = ADAR_PIXLITE_MK3_FAMILY, .a4s_compatibility = true};
    assert(adar_responder_start(&identity, true) == ESP_OK && task && task_context == &interface);
    fixture_policy.enabled = false;
    if (!setjmp(stop)) task(task_context);
    assert(opens == 0 && closes == 0); /* Default-off mode opens no listener. */
    fixture_policy.enabled = true; outer_delays = 0;
    if (!setjmp(stop)) task(task_context);
    assert(opens == 1 && closes == 1 && !fixture_policy.enabled);
    fixture_policy.enabled = true; outer_delays = receive_cycles = 0; stop_after = 2; rebind = true;
    if (!setjmp(stop)) task(task_context);
    assert(opens == 3 && closes == 3 && receive_cycles == 2); /* Address change rebind, then toggle-off closes. */
    fixture_policy.enabled = true;
    adar_panel_interface_t panel = {.address = 0xc000020a, .netmask = 0xffffff00};
    assert(esp_netif_get_mac(&interface, panel.mac) == ESP_OK);
    struct sockaddr_in sender = {.sin_family = AF_INET, .sin_port = host16(54321)};
    assert(parse_ip(AF_INET, "192.0.2.100", &sender.sin_addr));
    uint8_t request[32] = {'D','i','s','c','P','r','o','t',0x12,3,1,1};
    memcpy(request + 12, panel.mac, 6); request[18] = 255;
    const uint8_t settings[] = {192,0,2,55,255,255,255,0,0,0,0,0}; memcpy(request + 20, settings, sizeof(settings));
    assert(network_request(request, sizeof(request), &panel, panel.address, &sender, &fixture_policy, 5));
    assert(offers == 1 && !acknowledgements && offered.generation == 3 && offered.revision == 7 && offered.settings.address == 0xc0000237);
    const uint64_t original_offer = offered.offered_ms;
    clock_us += 200000;
    assert(network_request(request, sizeof(request), &panel, ADAR_DEVICE_GROUP, &sender, &fixture_policy, 5));
    assert(offers == 1 && !acknowledgements && offered.offered_ms == original_offer);
    completed = true; result = 0;
    network_ack(5, &panel, &fixture_policy);
    assert(acknowledgements == 1 && last_ack[19] == 0 && last_destination.sin_port == sender.sin_port &&
        host32(last_destination.sin_addr.s_addr) == ADAR_CLIENT_GROUP && !memcmp(last_ack + 12, panel.mac, 6));
    clock_us += 200000;
    assert(network_request(request, sizeof(request), &panel, UINT32_MAX, &sender, &fixture_policy, 5));
    assert(offers == 1 && acknowledgements == 2 && last_destination.sin_addr.s_addr == UINT32_MAX);
    panel_ethernet_publish(PANEL_ETHERNET_TRIAL); clock_us += 200000;
    assert(network_request(request, sizeof(request), &panel, ADAR_DEVICE_GROUP, &sender, &fixture_policy, 5));
    assert(offers == 1 && acknowledgements == 3 && last_ack[19] == 2); /* Never replay stale success after another network change. */
    clock_us += 200000; request[18] = 0;
    assert(network_request(request, sizeof(request), &panel, ADAR_DEVICE_GROUP, &sender, &fixture_policy, 5));
    assert(offers == 1 && last_ack[19] == 2);
    clock_us += 200000; request[18] = 255; request[25] = 0;
    assert(network_request(request, sizeof(request), &panel, ADAR_DEVICE_GROUP, &sender, &fixture_policy, 5));
    assert(offers == 1 && last_ack[19] == 1);
    request[12] ^= 2; const unsigned before = acknowledgements;
    assert(!network_request(request, sizeof(request), &panel, ADAR_DEVICE_GROUP, &sender, &fixture_policy, 5));
    assert(acknowledgements == before);
    puts("Actual ADAR responder passed disabled silence, interface rebind/stop, targeted IP handoff, no premature success, retry coalescing, reply routing and stale-result refusal.");
}

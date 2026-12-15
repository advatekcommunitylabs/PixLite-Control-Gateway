#ifndef ADAR_SOCKET_HOST_H
#define ADAR_SOCKET_HOST_H
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "esp_err.h"
#include "cJSON.h"
#include "adar_wire.h"
#ifndef EWOULDBLOCK
#define EWOULDBLOCK EAGAIN
#endif

/* Deliberately held socket/netif methods. No operating-system socket opens. */
typedef unsigned socklen_t;
typedef int esp_netif_t;
struct in_addr { uint32_t s_addr; };
struct sockaddr { unsigned short sa_family; char sa_data[14]; };
struct sockaddr_in { unsigned short sin_family, sin_port; struct in_addr sin_addr; char zero[8]; };
struct ip_mreq { struct in_addr imr_multiaddr, imr_interface; };
typedef struct { uint32_t addr; } held_ip4_t;
typedef struct { held_ip4_t ip, netmask, gw; } esp_netif_ip_info_t;
enum { AF_INET = 2, SOCK_DGRAM = 2, IPPROTO_UDP = 17, IPPROTO_IP = 0,
       IP_MULTICAST_IF = 1, IP_ADD_MEMBERSHIP, IP_MULTICAST_TTL,
       SOL_SOCKET = 4, SO_BROADCAST = 5, SO_RCVTIMEO = 6, INADDR_ANY = 0 };
struct timeval { long tv_sec, tv_usec; };

static uint16_t host16(uint16_t n) { return (uint16_t)((n >> 8) | (n << 8)); }
static int parse_ip(int family, const char *text, void *destination)
{
    assert(family == AF_INET);
    unsigned a, b, c, d; char tail;
    if (sscanf(text, "%u.%u.%u.%u%c", &a, &b, &c, &d, &tail) != 4 ||
        a > 255 || b > 255 || c > 255 || d > 255) return 0;
    unsigned char *bytes = destination;
    bytes[0] = a; bytes[1] = b; bytes[2] = c; bytes[3] = d;
    return 1;
}
#ifdef __TINYC__
static size_t strnlen(const char *text, size_t limit)
{
    size_t length = 0;
    while (length < limit && text[length]) ++length;
    return length;
}
#endif

static esp_netif_t interface;
static esp_netif_ip_info_t info;
static bool link, no_interface, fail_socket, fail_bind, fail_option, fail_send, fail_receive;
static int opens, closes, sends, receives, options;
static int64_t clock_us;
static unsigned reply_count, replied, cap;
static uint32_t destinations[3];
static uint16_t excluded_counts[3];
static const char *reply = "{\"prodFamily\":1349089331,\"ipAddr\":\"192.0.2.44\","
    "\"macAddr\":\"02ABCDEF0001\",\"prodName\":\"PixLite A4-S Mk3\"}";

static bool board_ethernet_ch390_link_up(void) { return link; }
static esp_netif_t *esp_netif_get_handle_from_ifkey(const char *key)
{ assert(!strcmp(key, "ETH_DEF")); return no_interface ? NULL : &interface; }
static esp_err_t esp_netif_get_ip_info(esp_netif_t *netif, esp_netif_ip_info_t *value)
{ assert(netif == &interface); *value = info; return ESP_OK; }
static esp_err_t esp_netif_get_mac(esp_netif_t *netif, uint8_t *mac)
{ const uint8_t own[] = {2,0xab,0xcd,0xef,0,0xff}; assert(netif == &interface); memcpy(mac, own, sizeof(own)); return ESP_OK; }
static int64_t esp_timer_get_time(void) { return clock_us; }
static int held_socket(int family, int type, int protocol)
{ assert(family == AF_INET && type == SOCK_DGRAM && protocol == IPPROTO_UDP); ++opens; return fail_socket ? -1 : 5; }
static int held_close(int fd) { assert(fd == 5); ++closes; return 0; }
static int held_bind(int fd, const struct sockaddr *address, socklen_t length)
{
    const struct sockaddr_in *source = (const struct sockaddr_in *)address;
    assert(fd == 5 && length == sizeof(*source) && source->sin_family == AF_INET);
    assert(source->sin_addr.s_addr == INADDR_ANY && source->sin_port == 0);
    return fail_bind ? -1 : 0;
}
static int held_option(int fd, int level, int option, const void *value, socklen_t length)
{
    assert(fd == 5); ++options;
    if (option == IP_MULTICAST_IF) {
        assert(level == IPPROTO_IP && length == sizeof(struct in_addr));
        assert(((const struct in_addr *)value)->s_addr == info.ip.addr);
    } else if (option == IP_ADD_MEMBERSHIP) {
        const struct ip_mreq *member = value;
        struct in_addr group; assert(parse_ip(AF_INET, "239.255.251.2", &group));
        assert(level == IPPROTO_IP && length == sizeof(*member));
        assert(member->imr_interface.s_addr == info.ip.addr && member->imr_multiaddr.s_addr == group.s_addr);
    } else if (option == IP_MULTICAST_TTL) {
        assert(level == IPPROTO_IP && length == 1 && *(const uint8_t *)value == 1);
    } else if (option == SO_BROADCAST) {
        assert(level == SOL_SOCKET && length == sizeof(int) && *(const int *)value == 1);
    } else {
        const struct timeval *timeout = value;
        assert(level == SOL_SOCKET && option == SO_RCVTIMEO && length == sizeof(*timeout));
        assert(timeout->tv_sec == 0 && timeout->tv_usec == 50000);
    }
    return fail_option ? -1 : 0;
}
static intptr_t held_send(int fd, const void *bytes, size_t length, int flags,
                          const struct sockaddr *address, socklen_t size)
{
    const struct sockaddr_in *destination = (const struct sockaddr_in *)address;
    adar_request_t request;
    assert(fd == 5 && !flags && size == sizeof(*destination) && sends < 3);
    assert(destination->sin_family == AF_INET && destination->sin_port == host16(49151));
    assert(adar_decode_request(bytes, length, &request));
    assert(request.family == ADAR_PIXLITE_MK3_FAMILY && request.oem == ADAR_WILDCARD);
    destinations[sends] = destination->sin_addr.s_addr;
    excluded_counts[sends++] = request.excluded_count;
    return fail_send ? -1 : (intptr_t)length;
}
static intptr_t held_receive(int fd, void *buffer, size_t capacity, int flags,
                             struct sockaddr *address, socklen_t *size)
{
    assert(fd == 5 && !flags && capacity == ADAR_MAX_RESPONSE_BYTES + 1);
    assert(*size == sizeof(struct sockaddr_in)); ++receives; clock_us += 50000;
    if (fail_receive) { errno = EIO; return -1; }
    if (replied >= reply_count) { errno = EAGAIN; return -1; }
    struct sockaddr_in *sender = (struct sockaddr_in *)address;
    *sender = (struct sockaddr_in){.sin_family = AF_INET};
    assert(parse_ip(AF_INET, "192.0.2.44", &sender->sin_addr));
    char generated[180];
    const char *body = reply;
    if (cap) {
        snprintf(generated, sizeof(generated), "{\"prodFamily\":1349089331,\"ipAddr\":\"192.0.2.44\","
            "\"macAddr\":\"02ABCDEF%04X\",\"prodName\":\"PixLite Mk3\"}", replied + 1);
        body = generated;
    }
    ++replied;
    return (intptr_t)adar_encode_response((const uint8_t *)body, strlen(body), buffer, capacity);
}

#define socket held_socket
#define close held_close
#define bind held_bind
#define setsockopt held_option
#define sendto held_send
#define recvfrom held_receive
#define inet_pton parse_ip
#define htons host16
#define ssize_t intptr_t

#endif

#include <stdio.h>
#include <stdlib.h>
#include "pixlite_osc_udp.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "unistd.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "Line %d: %s\n", __LINE__, #test); exit(1); } } while (0)

static const uint32_t address = UINT32_C(0x2a0200c0);
static const uint32_t sender = UINT32_C(0x050200c0);
static unsigned opens, closes, reads;
static bool refuse_socket, refuse_bind;
static struct sockaddr_in bound, from;
static int pending = -1;
static socklen_t from_length = sizeof(from);

int socket(int domain, int type, int protocol)
{
    CHECK(domain == AF_INET && type == SOCK_DGRAM && protocol == IPPROTO_UDP);
    ++opens;
    return refuse_socket ? -1 : 13;
}

int bind(int fd, const struct sockaddr *local, socklen_t size)
{
    CHECK(fd == 13 && size == sizeof(bound));
    memcpy(&bound, local, sizeof(bound));
    return refuse_bind ? -1 : 0;
}

int close(int fd)
{
    CHECK(fd == 13);
    ++closes;
    pending = -1;
    return 0;
}

int recvfrom(int fd, void *buffer, size_t capacity, int flags, struct sockaddr *source, socklen_t *size)
{
    CHECK(fd == 13 && capacity == PG_OSC_MAX_PACKET + 1 && flags == MSG_DONTWAIT);
    CHECK(*size == sizeof(from));
    ++reads;
    memcpy(source, &from, sizeof(from));
    *size = from_length;
    if (pending > 0) memset(buffer, 1, (size_t)pending);
    const int length = pending;
    pending = -1;
    return length;
}

int main(void)
{
    pg_osc_udp_t listener = PG_OSC_UDP_INITIALIZER;
    uint8_t packet[PG_OSC_MAX_PACKET + 1];
    CHECK(!pg_osc_udp_sync(&listener, address, 0, 1) && !opens);
    CHECK(!pg_osc_udp_sync(&listener, INADDR_NONE, 9000, 1) && !opens);

    refuse_socket = true;
    CHECK(!pg_osc_udp_sync(&listener, address, 9000, 1) && opens == 1 && !closes);
    refuse_socket = false;
    refuse_bind = true;
    CHECK(!pg_osc_udp_sync(&listener, address, 9000, 1) && opens == 2 && closes == 1);
    CHECK(pg_osc_udp_read(&listener, sender, packet) == 0 && !reads);
    refuse_bind = false;
    CHECK(pg_osc_udp_sync(&listener, address, 9000, 1) && opens == 3);
    CHECK(bound.sin_family == AF_INET && bound.sin_addr.s_addr == address && bound.sin_port == htons(9000));
    CHECK(pg_osc_udp_sync(&listener, address, 9000, 1) && opens == 3 && closes == 1);

    from.sin_family = AF_INET;
    from.sin_addr.s_addr = sender;
    pending = PG_OSC_MAX_PACKET;
    CHECK(pg_osc_udp_read(&listener, sender, packet) == PG_OSC_MAX_PACKET);
    pending = PG_OSC_MAX_PACKET + 1;
    CHECK(pg_osc_udp_read(&listener, sender, packet) == -1);
    pending = 0;
    CHECK(pg_osc_udp_read(&listener, sender, packet) == -1);
    pending = 16;
    CHECK(pg_osc_udp_read(&listener, address, packet) == -1);
    from_length = 2;
    pending = 16;
    CHECK(pg_osc_udp_read(&listener, sender, packet) == -1);
    from_length = sizeof(from);

    // A profile change on the same IP and port must discard a queued packet.
    pending = 16;
    CHECK(pg_osc_udp_sync(&listener, address, 9000, 2) && opens == 4 && closes == 2);
    CHECK(pg_osc_udp_read(&listener, sender, packet) == 0);
    CHECK(pg_osc_udp_sync(&listener, address, 9001, 2) && opens == 5 && closes == 3);
    CHECK(pg_osc_udp_sync(&listener, address + 1, 9001, 2) && opens == 6 && closes == 4);
    CHECK(!pg_osc_udp_sync(&listener, 0, 9001, 2) && closes == 5);
    CHECK(pg_osc_udp_read(&listener, sender, packet) == 0);
    return 0;
}

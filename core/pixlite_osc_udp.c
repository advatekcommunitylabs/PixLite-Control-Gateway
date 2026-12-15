/* SPDX-License-Identifier: MIT */
#include "pixlite_osc_udp.h"

#include "lwip/inet.h"
#include "lwip/sockets.h"
#include <unistd.h>

bool pg_osc_udp_sync(pg_osc_udp_t *listener, uint32_t address, uint16_t port, unsigned generation)
{
    const bool enabled = address && address != INADDR_NONE && port;
    if (listener->socket_fd >= 0) {
        if (enabled && listener->address == address && listener->port == port &&
            listener->generation == generation) return true;
        // Discard queued packets before listening on a new interface or profile.
        close(listener->socket_fd);
        listener->socket_fd = -1;
    }
    if (!enabled) return false;
    const int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) return false;
    struct sockaddr_in local = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr.s_addr = address,
    };
    if (bind(fd, (struct sockaddr *)&local, sizeof(local)) < 0) {
        close(fd);
        return false;
    }
    *listener = (pg_osc_udp_t){.socket_fd = fd, .address = address, .port = port, .generation = generation};
    return true;
}

int pg_osc_udp_read(const pg_osc_udp_t *listener, uint32_t sender, uint8_t packet[PG_OSC_MAX_PACKET + 1])
{
    if (listener->socket_fd < 0 || !sender) return 0;
    struct sockaddr_in source = {0};
    socklen_t size = sizeof(source);
    const int bytes = recvfrom(listener->socket_fd, packet, PG_OSC_MAX_PACKET + 1, MSG_DONTWAIT,
                               (struct sockaddr *)&source, &size);
    if (bytes < 0) return 0;
    // Reading one extra byte distinguishes an oversized packet from an exact
    // maximum-sized OSC command, even when recvfrom truncates the datagram.
    if (!bytes || bytes > PG_OSC_MAX_PACKET || size < sizeof(source) ||
        source.sin_family != AF_INET || source.sin_addr.s_addr != sender) return -1;
    return bytes;
}

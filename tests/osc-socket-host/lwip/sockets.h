#pragma once

#include <stddef.h>
#include <stdint.h>

#define AF_INET 2
#define SOCK_DGRAM 2
#define IPPROTO_UDP 17
#define MSG_DONTWAIT 8

typedef unsigned socklen_t;
struct sockaddr { uint16_t sa_family; };
struct in_addr { uint32_t s_addr; };
struct sockaddr_in { uint16_t sin_family, sin_port; struct in_addr sin_addr; };

int socket(int domain, int type, int protocol);
int bind(int fd, const struct sockaddr *address, socklen_t size);
int recvfrom(int fd, void *buffer, size_t capacity, int flags, struct sockaddr *source, socklen_t *size);

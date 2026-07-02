#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "udp_client.h"

static void udp_client_destroy(Socket *self)
{
    if (!self) {
        return;
    }

    if (self->sock_fd >= 0) {
        close(self->sock_fd);
        self->sock_fd = -1;
    }

    free(self);
}

static const SocketOps udp_client_ops = {
    .destroy = udp_client_destroy,
};

Socket* udp_client_create(const char *dst_ip, uint16_t dst_port)
{
    int udp_prio = 6;
    struct sockaddr_in *addr;
    Socket *self;

    self = (Socket *)malloc(sizeof(*self));
    if (!self) {
        perror("udp_client malloc");
        return NULL;
    }

    memset(self, 0, sizeof(*self));
    self->ops = &udp_client_ops;
    self->sock_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (self->sock_fd < 0) {
        perror("socket");
        self->ops->destroy(self);
        return NULL;
    }

    if (setsockopt(self->sock_fd, SOL_SOCKET, SO_PRIORITY,
                   &udp_prio, sizeof(udp_prio)) < 0) {
        perror("setsockopt SO_PRIORITY udp");
        self->ops->destroy(self);
        return NULL;
    }

    addr = (struct sockaddr_in *)&self->addr;
    addr->sin_family = AF_INET;
    addr->sin_port = htons(dst_port);
    if (inet_pton(AF_INET, dst_ip, &addr->sin_addr) <= 0) {
        perror("inet_pton");
        self->ops->destroy(self);
        return NULL;
    }
    self->addr_len = sizeof(*addr);

    return self;
}

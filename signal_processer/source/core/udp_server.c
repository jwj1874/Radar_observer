#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "udp_server.h"

static void udp_server_destroy(Socket *self)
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

static const SocketOps udp_server_ops = {
    .destroy = udp_server_destroy,
};

Socket* udp_server_create(uint16_t rx_port)
{
    int opt = 1;
    int udp_prio = 5;
    int bfs = 1024 * 1024 * 1024;
    struct sockaddr_in *addr;
    Socket *self;

    self = (Socket *)malloc(sizeof(*self));
    if (!self) {
        perror("udp_server malloc");
        return NULL;
    }

    memset(self, 0, sizeof(*self));
    self->ops = &udp_server_ops;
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

    setsockopt(self->sock_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    setsockopt(self->sock_fd, SOL_SOCKET, SO_RCVBUF, &bfs, sizeof(bfs));

    addr = (struct sockaddr_in *)&self->addr;
    addr->sin_family = AF_INET;
    addr->sin_addr.s_addr = INADDR_ANY;
    addr->sin_port = htons(rx_port);
    self->addr_len = sizeof(*addr);

    if (bind(self->sock_fd, (const struct sockaddr *)addr, self->addr_len) < 0) {
        perror("bind");
        self->ops->destroy(self);
        return NULL;
    }

    return self;
}

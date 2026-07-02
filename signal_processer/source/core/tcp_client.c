#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "tcp_client.h"

static void tcp_client_destroy(Socket *self)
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

static const SocketOps tcp_client_ops = {
    .destroy = tcp_client_destroy,
};

Socket* tcp_client_create(const char *dst_ip, uint16_t dst_port)
{
    int tcp_prio = 4;
    int snd = 1073741824;
    int rcv = 1073741824;
    struct sockaddr_in *addr;
    Socket *self;

    self = (Socket *)malloc(sizeof(*self));
    if (!self) {
        perror("tcp_client malloc");
        return NULL;
    }

    memset(self, 0, sizeof(*self));
    self->ops = &tcp_client_ops;
    self->sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (self->sock_fd < 0) {
        perror("socket");
        self->ops->destroy(self);
        return NULL;
    }

    if (setsockopt(self->sock_fd, SOL_SOCKET, SO_PRIORITY,
                   &tcp_prio, sizeof(tcp_prio)) < 0) {
        perror("setsockopt SO_PRIORITY tcp");
        self->ops->destroy(self);
        return NULL;
    }

    setsockopt(self->sock_fd, SOL_SOCKET, SO_SNDBUF, &snd, sizeof(snd));
    setsockopt(self->sock_fd, SOL_SOCKET, SO_RCVBUF, &rcv, sizeof(rcv));

    addr = (struct sockaddr_in *)&self->addr;
    addr->sin_family = AF_INET;
    addr->sin_port = htons(dst_port);
    if (inet_pton(AF_INET, dst_ip, &addr->sin_addr) <= 0) {
        perror("inet_pton");
        self->ops->destroy(self);
        return NULL;
    }
    self->addr_len = sizeof(*addr);

    if (connect(self->sock_fd, (struct sockaddr *)addr, self->addr_len) < 0) {
        perror("connect");
        self->ops->destroy(self);
        return NULL;
    }

    return self;
}

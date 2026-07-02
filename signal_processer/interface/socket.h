#ifndef SOCKET_H
#define SOCKET_H

#include <sys/socket.h>

typedef struct Socket Socket;

typedef struct {
    void (*destroy)(Socket *base);
} SocketOps;

struct Socket {
    const SocketOps *ops;
    int sock_fd;
    struct sockaddr_storage addr;
    socklen_t addr_len;
};

#endif

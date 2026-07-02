#ifndef TCP_CLIENT_H
#define TCP_CLIENT_H

#include <stdint.h>

#include "socket.h"

Socket* tcp_client_create(const char *dst_ip, uint16_t dst_port);

#endif

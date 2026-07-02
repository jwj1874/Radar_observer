#ifndef UDP_CLIENT_H
#define UDP_CLIENT_H

#include <stdint.h>

#include "socket.h"

Socket* udp_client_create(const char *dst_ip, uint16_t dst_port);

#endif

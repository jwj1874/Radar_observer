#ifndef UDP_SERVER_H
#define UDP_SERVER_H

#include <stdint.h>

#include "socket.h"

Socket* udp_server_create(uint16_t rx_port);

#endif

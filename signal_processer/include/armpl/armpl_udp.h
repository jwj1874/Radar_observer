#ifndef ARMPL_UDP_H
#define ARMPL_UDP_H

#include "udp.h"

#define PACKET_SIZE (4192)  /* 24 bytes */

typedef struct {
    Udp base;
    Socket *socket;
} ArmplUdp;

Udp* armpl_udp_create(Socket *socket);

#endif

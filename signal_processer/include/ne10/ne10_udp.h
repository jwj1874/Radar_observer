#ifndef NE10_UDP_H
#define NE10_UDP_H

#include "udp.h"

#define PACKET_SIZE (4192)  /* 24 bytes */

typedef struct {
    Udp base;
    Socket *socket;
} Ne10Udp;

Udp* ne10_udp_create(Socket *socket);

#endif

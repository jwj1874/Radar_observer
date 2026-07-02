#ifndef FFTW_UDP_H
#define FFTW_UDP_H

#include "udp.h"

#define PACKET_SIZE (4192)  /* 24 bytes */

typedef struct {
    Udp base;
    Socket *socket;
} FftwUdp;

Udp* fftw_udp_create(Socket *socket);

#endif

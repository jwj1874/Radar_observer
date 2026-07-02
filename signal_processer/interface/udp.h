#ifndef UDP_H
#define UDP_H

#include <stdint.h>

#include "socket.h"

typedef struct {
    uint32_t dwell_id;
    uint32_t target_num;
    float theta;
    float phi;
    double pc_time;
    double mti_time;
    double mtd_time;
    double cfar_time;
    double cluster_time;
} meta_data_t;

typedef struct {
    float distance;
    float speed;
} sig_processing_data_t;

typedef struct Udp Udp;

typedef struct {
    int (*loop)(Udp *self, const int rp, const int found, const sig_processing_data_t *data, const double *execution_time, float angle);
    void (*destroy)(Udp *base);
} UdpOps;

struct Udp {
    const UdpOps *ops;  
};

Udp* udp_create(const char *backend, Socket *socket);

#endif

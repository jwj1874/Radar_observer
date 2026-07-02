#ifndef SEND_GRAPH_DATA_H
#define SEND_GRAPH_DATA_H

#include <stdint.h>

#include "socket.h"

typedef struct SendGraphData SendGraphData;

typedef struct {
    int (*loop)(SendGraphData *self, uint32_t dwell_id, uint32_t num_fasttime, uint32_t num_pulses, 
                const void *rxsig, const void *pc_map, const float *power_map, const float *threshold_map,const int *det_mask);
    void (*destroy)(SendGraphData* base);
} SendGraphDataOps;

struct SendGraphData {
    const SendGraphDataOps *ops;
};

SendGraphData* send_graph_data_create(const char *backend, const char *proto, Socket *socket);

#endif /* SEND_GRAPH_DATA_H */

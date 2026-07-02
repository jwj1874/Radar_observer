#ifndef CLUSTER_H
#define CLUSTER_H

#include "udp.h"
#include "mtd.h"
#include "signal_io.h"

#define MAX_TARGET_NUM 30

typedef struct Cluster Cluster;

typedef struct {
    int (*loop)(Cluster *self,
                const int *det_mask,
                const float *power_map,
                sig_processing_data_t *out,
                int max_targets,
                const mtd_result_t *result,
                double *time);
    void (*destroy)(Cluster *base);
} ClusterOps;

struct Cluster {
    const ClusterOps *ops;
};

Cluster* cluster_create(const char *backend, const input_t *input, const int rr, const int dr);

#endif

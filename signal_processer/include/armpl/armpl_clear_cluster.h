#ifndef ARMPL_CLEAR_CLUSTER_H
#define ARMPL_CLEAR_CLUSTER_H

#include <stdint.h>

#include "cluster.h"

typedef struct {
    int r;
    int d;
} ArmplClearClusterNode;

typedef struct {
    int peak_r;
    int peak_d;
    float peak_power;
} ArmplClearClusterPeak;

typedef struct {
    Cluster base;
    int num_range_bins;
    int num_doppler_bins;
    int total;
    int range_radius;
    int doppler_radius;
    float fs;
    float c;
    uint8_t *visited;
    ArmplClearClusterNode *queue;
    ArmplClearClusterPeak *clusters;
} ArmplClearCluster;

Cluster* armpl_clear_cluster_create(const input_t *input, const int rr, const int dr);

#endif

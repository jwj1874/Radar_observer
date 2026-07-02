#ifndef ARMPL_CLUSTER_H
#define ARMPL_CLUSTER_H

#include <stdint.h>

#include "cluster.h"

typedef struct {
    int r;
    int d;
} ArmplClusterNode;

typedef struct {
    int peak_r;
    int peak_d;
    float peak_power;
} ArmplClusterPeak;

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
    ArmplClusterNode *queue;
    ArmplClusterPeak *clusters;
} ArmplCluster;

Cluster* armpl_cluster_create(const input_t *input, const int rr, const int dr);

#endif

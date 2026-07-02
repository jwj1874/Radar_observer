#ifndef NE10_CLUSTER_H
#define NE10_CLUSTER_H

#include <stdint.h>

#include "cluster.h"

typedef struct {
    int r;
    int d;
} Ne10ClusterNode;

typedef struct {
    int peak_r;
    int peak_d;
    float peak_power;
} Ne10ClusterPeak;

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
    Ne10ClusterNode *queue;
    Ne10ClusterPeak *clusters;
} Ne10Cluster;

Cluster* ne10_cluster_create(const input_t *input, const int rr, const int dr);

#endif

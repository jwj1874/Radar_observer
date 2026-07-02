#ifndef FFTW_CLUSTER_H
#define FFTW_CLUSTER_H

#include <stdint.h>

#include "cluster.h"

typedef struct {
    int r;
    int d;
} FftwClusterNode;

typedef struct {
    int peak_r;
    int peak_d;
    float peak_power;
} FftwClusterPeak;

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
    FftwClusterNode *queue;
    FftwClusterPeak *clusters;
} FftwCluster;

Cluster* fftw_cluster_create(const input_t *input, const int rr, const int dr);

#endif

#ifndef NE10_CFAR_H
#define NE10_CFAR_H

#include "cfar.h"

typedef struct {
    CFAR base;
    int num_train_r;
    int num_train_d;
    int num_guard_r;
    int num_guard_d;
    int num_range_bins;
    int num_doppler_bins;
    float scale;
    float *col_sum_outer;
    float *col_sum_guard;
} Ne10CFAR;

CFAR* ne10_cfar_create(const input_t *input,
                       int tr,
                       int td,
                       int gr,
                       int gd,
                       float pfa,
                       float **power_map,
                       float **threshold_map,
                       int **det_mask);

#endif

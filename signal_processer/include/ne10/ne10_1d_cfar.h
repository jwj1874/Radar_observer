#ifndef NE10_1D_CFAR_H
#define NE10_1D_CFAR_H

#include "cfar.h"

typedef struct {
    CFAR base;
    int num_train_r;
    int num_guard_r;
    int num_range_bins;
    int num_doppler_bins;
    float scale;
    float *col_sum_outer;
    float *col_sum_guard;
} Ne101DCFAR;

CFAR* ne10_1d_cfar_create(const input_t *input,
                           int tr,
                           int gr,
                           float pfa,
                           float **power_map,
                           float **threshold_map,
                           int **det_mask);

#endif

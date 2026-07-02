#ifndef ARMPL_NAIVE_CFAR_H
#define ARMPL_NAIVE_CFAR_H

#include "cfar.h"

typedef struct {
    CFAR base;
    int num_train_r;
    int num_train_d;
    int num_guard_r;
    int num_guard_d;
    int num_range_bins;
    int num_doppler_bins;
    float final_scale;  /* pfa^(-1/N) - 1 */
} ArmplNaiveCFAR;

CFAR* armpl_naive_cfar_create(const input_t *input,
                              int tr, int td, int gr, int gd, float pfa,
                              float **power_map,
                              float **threshold_map,
                              int **det_mask);

#endif

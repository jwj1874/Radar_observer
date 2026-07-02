#ifndef ARMPL_SAT_CFAR_H
#define ARMPL_SAT_CFAR_H

#include "cfar.h"

typedef struct {
    CFAR base;
    int num_train_r;
    int num_train_d;
    int num_guard_r;
    int num_guard_d;
    int num_range_bins;
    int num_doppler_bins;
    float final_scale;
    float *sat;     /* summed area table [nr * nd] */
} ArmplSatCFAR;

CFAR* armpl_sat_cfar_create(const input_t *input,
                            int tr, int td, int gr, int gd, float pfa,
                            float **power_map,
                            float **threshold_map,
                            int **det_mask);

#endif

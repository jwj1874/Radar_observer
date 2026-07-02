#ifndef ARMPL_CLEAR_MTI_H
#define ARMPL_CLEAR_MTI_H

#include "mti.h"

typedef struct {
    MTI base;
    int range_bins;
    int num_pulses;
    int order;
} ArmplClearMTI;

MTI* armpl_clear_mti_create(const input_t *input, int o, void **rxsig_mti);

#endif

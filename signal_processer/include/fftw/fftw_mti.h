#ifndef FFTW_MTI_H
#define FFTW_MTI_H

#include "mti.h"

typedef struct {
    MTI base;
    int range_bins;
    int num_pulses;
    int order;
} FftwMTI;

MTI* fftw_mti_create(const input_t *input, int o, void **rxsig_mti);

#endif

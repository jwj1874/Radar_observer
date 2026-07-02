#ifndef ARMPL_MTD_H
#define ARMPL_MTD_H

#include <complex.h>
#include <fftw3.h>

#include "mtd.h"

#ifndef M_PI
#define M_PI 3.1415927f
#endif

typedef struct {
    MTD base;
    int range_bins; 
    int num_pulses;
    int nfft;
    float prf;
    float fc;
    float c;
    float *win;
    int num_threads;
    fftwf_complex **thread_in;
    fftwf_complex **thread_out;
    fftwf_plan *thread_plan;
} ArmplMTD;

MTD* armpl_mtd_create(const input_t *input, mtd_result_t *result);

#endif

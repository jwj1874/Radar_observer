#ifndef ARMPL_SERIAL_MTD_H
#define ARMPL_SERIAL_MTD_H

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
    fftwf_complex *in_batch;    /* [range_bins * nfft] */
    fftwf_complex *out_batch;   /* [range_bins * nfft] */
    fftwf_plan plan;            /* batch forward: in_batch -> out_batch */
} ArmplSerialMTD;

MTD* armpl_serial_mtd_create(const input_t *input, mtd_result_t *result);

#endif

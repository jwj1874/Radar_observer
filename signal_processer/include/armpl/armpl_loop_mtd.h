#ifndef ARMPL_LOOP_MTD_H
#define ARMPL_LOOP_MTD_H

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
    fftwf_complex *in;   /* [nfft] single-row input buffer */
    fftwf_complex *out;  /* [nfft] single-row output buffer */
    fftwf_plan plan;     /* forward: in -> out */
} ArmplLoopMTD;

MTD* armpl_loop_mtd_create(const input_t *input, mtd_result_t *result);

#endif

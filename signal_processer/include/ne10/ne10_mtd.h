#ifndef NE10_MTD_H
#define NE10_MTD_H

#include <NE10.h>

#include "mtd.h"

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
    ne10_fft_cpx_float32_t **thread_in;
    ne10_fft_cpx_float32_t **thread_out;
    ne10_fft_cfg_float32_t *thread_cfg;
} Ne10MTD;

MTD* ne10_mtd_create(const input_t *input, mtd_result_t *result);

#endif

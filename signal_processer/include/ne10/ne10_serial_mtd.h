#ifndef NE10_SERIAL_MTD_H
#define NE10_SERIAL_MTD_H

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
    ne10_fft_cpx_float32_t *in;     /* single buffer [nfft] */
    ne10_fft_cpx_float32_t *out;    /* single buffer [nfft] */
    ne10_fft_cfg_float32_t cfg;
} Ne10SerialMTD;

MTD* ne10_serial_mtd_create(const input_t *input, mtd_result_t *result);

#endif

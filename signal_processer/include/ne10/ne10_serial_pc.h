#ifndef NE10_SERIAL_PC_H
#define NE10_SERIAL_PC_H

#include "pc.h"
#include <NE10.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    float fs_hz;
    float pulsewidth_s;
    float sweepbandwidth_hz;
    int use_window;
    int taylor_nbar;
    float taylor_sll_db;
} Ne10SerialPCConfig;

typedef struct {
    PC base;
    int fast_time;
    int num_pulses;
    int num_pulse_samp;
    int nfft_conv;
    ne10_fft_cpx_float32_t *pc_pulse_range;
    ne10_fft_cpx_float32_t *wav;
    ne10_fft_cpx_float32_t *h;
    ne10_fft_cpx_float32_t *x_pad;   /* single buffer [nfft_conv] */
    ne10_fft_cpx_float32_t *X;       /* single buffer [nfft_conv] */
    ne10_fft_cpx_float32_t *Y;       /* single buffer [nfft_conv] */
    ne10_fft_cpx_float32_t *h_pad;
    ne10_fft_cpx_float32_t *H;
    ne10_fft_cfg_float32_t cfg;      /* single config */
} Ne10SerialPC;

PC* ne10_serial_pc_create(const input_t *input, void **rxsig_pc);

#endif

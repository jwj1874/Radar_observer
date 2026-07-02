#ifndef ARMPL_SERIAL_PC_H
#define ARMPL_SERIAL_PC_H

#include "pc.h"
#include <complex.h>
#include <fftw3.h>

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
} ArmplSerialPCConfig;

typedef struct {
    PC base;
    int fast_time;
    int num_pulses;
    int num_pulse_samp;
    int nfft_conv;
    fftwf_complex *pc_pulse_range;
    fftwf_complex *wav;
    fftwf_complex *h;
    fftwf_complex *x_pad_all;   /* [num_pulses * nfft_conv] */
    fftwf_complex *X_all;       /* [num_pulses * nfft_conv] */
    fftwf_complex *Y_all;       /* [num_pulses * nfft_conv] */
    fftwf_complex *h_pad;
    fftwf_complex *H;
    fftwf_plan plan_x_fwd;      /* batch forward: x_pad_all -> X_all */
    fftwf_plan plan_h_fwd;
    fftwf_plan plan_inv;        /* batch inverse: Y_all -> x_pad_all */
} ArmplSerialPC;

PC* armpl_serial_pc_create(const input_t *input, void **rxsig_pc);

#endif

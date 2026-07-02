#ifndef ARMPL_LOOP_PC_H
#define ARMPL_LOOP_PC_H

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
} ArmplLoopPCConfig;

typedef struct {
    PC base;
    int fast_time;
    int num_pulses;
    int num_pulse_samp;
    int nfft_conv;
    fftwf_complex *wav;
    fftwf_complex *h;
    fftwf_complex *x_pad;   /* single buffer [nfft_conv] */
    fftwf_complex *h_pad;
    fftwf_complex *X;       /* single buffer [nfft_conv] */
    fftwf_complex *H;
    fftwf_complex *Y;       /* single buffer [nfft_conv] */
    fftwf_plan plan_x_fwd;
    fftwf_plan plan_h_fwd;
    fftwf_plan plan_inv;
} ArmplLoopPC;

PC* armpl_loop_pc_create(const input_t *input, void **rxsig_pc);

#endif

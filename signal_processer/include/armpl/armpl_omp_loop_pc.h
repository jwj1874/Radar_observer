#ifndef ARMPL_OMP_LOOP_PC_H
#define ARMPL_OMP_LOOP_PC_H

#include "pc.h"
#include <complex.h>
#include <fftw3.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define ARMPL_OMP_LOOP_MAX_THREADS 64

typedef struct {
    float fs_hz;
    float pulsewidth_s;
    float sweepbandwidth_hz;
    int use_window;
    int taylor_nbar;
    float taylor_sll_db;
} ArmplOmpLoopPCConfig;

typedef struct {
    PC base;
    int fast_time;
    int num_pulses;
    int num_pulse_samp;
    int nfft_conv;
    int num_threads;
    fftwf_complex *wav;
    fftwf_complex *h;
    fftwf_complex *h_pad;
    fftwf_complex *H;
    fftwf_complex *x_pad[ARMPL_OMP_LOOP_MAX_THREADS];       /* per-thread forward input / inverse output */
    fftwf_complex *X[ARMPL_OMP_LOOP_MAX_THREADS];           /* per-thread forward output */
    fftwf_complex *Y[ARMPL_OMP_LOOP_MAX_THREADS];           /* per-thread multiply output */
    fftwf_plan plan_x_fwd[ARMPL_OMP_LOOP_MAX_THREADS];      /* per-thread: x_pad[t] -> X[t] */
    fftwf_plan plan_inv[ARMPL_OMP_LOOP_MAX_THREADS];        /* per-thread: Y[t] -> x_pad[t] */
    fftwf_plan plan_h_fwd;
} ArmplOmpLoopPC;

PC* armpl_omp_loop_pc_create(const input_t *input, void **rxsig_pc);

#endif

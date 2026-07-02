#ifndef ARMPL_PC_H
#define ARMPL_PC_H

#include "pc.h"
#include <complex.h>
#include <fftw3.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define MAX_THREADS 4

typedef struct {
    float fs_hz;
    float pulsewidth_s;
    float sweepbandwidth_hz;
    int use_window;          /* 0 or 1 */
    int taylor_nbar;         /* MATLAB: taylorwin(L,nbar) */
    float taylor_sll_db;     /* used only if you later want 3-arg form */
} ArmplPCConfig;

typedef struct {
    PC base;
    int fast_time;
    int num_pulses;
    int num_pulse_samp;
    fftwf_complex *pc_pulse_range;
    fftwf_complex *wav;
    fftwf_complex *h;
    fftwf_complex *x_pad[MAX_THREADS];
    fftwf_complex *h_pad;
    fftwf_complex *X[MAX_THREADS];
    fftwf_complex *H;
    fftwf_complex *Y[MAX_THREADS];
    fftwf_plan plan_x_fwd[MAX_THREADS];
    fftwf_plan plan_h_fwd;
    fftwf_plan plan_inv[MAX_THREADS];
    int num_threads;
} ArmplPC;

PC* armpl_pc_create(const input_t *input, void **rxsig_pc);

#endif

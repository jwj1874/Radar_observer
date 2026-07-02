#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <armpl.h>
#include <time.h>

#include "armpl_loop_pc.h"

static double safe_acosh(double x)
{
    if (x < 1.0) x = 1.0;
    return log(x + sqrt(x * x - 1.0));
}

static int next_pow2(int x)
{
    int p = 1;
    while (p < x) p <<= 1;
    return p;
}

static int pc_num_pulse_samples(float fs_hz, float pulsewidth_s)
{
    if (fs_hz <= 0.0f || pulsewidth_s <= 0.0f) return -1;
    return (int)lroundf(fs_hz * pulsewidth_s);
}

static int pc_build_lfm_reference(const ArmplLoopPCConfig *cfg, fftwf_complex *wav, int num_pulse_samp)
{
    if (!cfg || !wav || num_pulse_samp < 0) return -1;
    if (cfg->fs_hz <= 0.0f || cfg->pulsewidth_s <= 0.0f || cfg->sweepbandwidth_hz <= 0.0f) return -2;

    const float fs = cfg->fs_hz;
    const float T  = cfg->pulsewidth_s;
    const float B  = cfg->sweepbandwidth_hz;
    const float mu = B / T;

    for (int n = 0; n < num_pulse_samp; ++n) {
        float t = (float)n / fs;
        float phase = (float)M_PI * mu * t * t;
        wav[n] = cosf(phase) + sinf(phase) * I;
    }
    return 0;
}

static int build_taylor_window(int L, int nbar, float sll_db, float *w)
{
    if (!w || L <= 0 || nbar <= 0) return -1;
    if (L == 1) { w[0] = 1.0f; return 0; }
    if (nbar == 1) { for (int n = 0; n < L; ++n) w[n] = 1.0f; return 0; }

    double A = safe_acosh(pow(10.0, fabs((double)sll_db) / 20.0)) / (double)M_PI;
    double sigma2 = ((double)nbar * (double)nbar) /
                    (A * A + ((double)nbar - 0.5) * ((double)nbar - 0.5));

    double *Fm = (double *)malloc(sizeof(double) * (size_t)(nbar - 1));
    if (!Fm) return -2;

    for (int m = 1; m <= nbar - 1; ++m) {
        double numer = 1.0, denom = 1.0;
        for (int n = 1; n <= nbar - 1; ++n) {
            numer *= 1.0 - (double)(m * m) /
                           (sigma2 * (A * A + ((double)n - 0.5) * ((double)n - 0.5)));
            if (n != m)
                denom *= 1.0 - (double)(m * m) / (double)(n * n);
        }
        double sign = ((m & 1) ? 1.0 : -1.0);
        Fm[m - 1] = 0.5 * sign * numer / denom;
    }

    for (int n = 0; n < L; ++n) {
        double x = ((double)n - 0.5 * (double)(L - 1)) / (double)L;
        double sum = 1.0;
        for (int m = 1; m <= nbar - 1; ++m)
            sum += 2.0 * Fm[m - 1] * cos(2.0 * (double)M_PI * (double)m * x);
        w[n] = (float)sum;
    }

    free(Fm);
    return 0;
}

static int pc_build_matched_filter(int use_window, int taylor_nbar, float taylor_sll_db,
                                   fftwf_complex *wav, fftwf_complex *h, int num_pulse_samp)
{
    if (!wav || !h || num_pulse_samp <= 0) return -1;

    float *win = NULL;
    if (use_window) {
        win = (float *)malloc(sizeof(float) * (size_t)num_pulse_samp);
        if (!win) return -2;
        if (taylor_nbar <= 0) taylor_nbar = 30;
        if (taylor_sll_db == 0.0f) taylor_sll_db = 30.0f;
        if (build_taylor_window(num_pulse_samp, taylor_nbar, taylor_sll_db, win) < 0) {
            free(win); return -3;
        }
    }

    for (int i = 0; i < num_pulse_samp; ++i) {
        int src = num_pulse_samp - 1 - i;
        float scale = use_window ? win[src] : 1.0f;
        h[i] = conjf(wav[src] * scale);
    }

    free(win);
    return 0;
}

static int pc_loop(PC *base, const void *x, void *y, double *time)
{
    struct timespec start, end;
    long sec, nsec;
    clock_gettime(CLOCK_MONOTONIC, &start);

    ArmplLoopPC *self = (ArmplLoopPC *)base;
    const float scale = 1.0f / (float)self->nfft_conv;
    const int clear_size = sizeof(fftwf_complex) * (self->nfft_conv - self->fast_time);

    if (!x || !y) return -1;

    for (int p = 0; p < self->num_pulses; ++p) {
        memcpy(self->x_pad, &((const fftwf_complex *)x)[p * self->fast_time],
               sizeof(fftwf_complex) * self->fast_time);
        memset(self->x_pad + self->fast_time, 0, clear_size);

        fftwf_execute(self->plan_x_fwd);

        for (int k = 0; k < self->nfft_conv; ++k)
            self->Y[k] = self->X[k] * self->H[k];

        fftwf_execute(self->plan_inv);

        /* Extract valid samples, scale, and write transposed: y[range][pulse] */
        for (int k = self->num_pulse_samp - 1; k < self->fast_time; ++k) {
            int r = k - (self->num_pulse_samp - 1);
            ((fftwf_complex *)y)[r * self->num_pulses + p] = self->x_pad[k] * scale;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = (double)sec + (double)nsec * 1e-9;
    return 0;
}

void armpl_loop_pc_destroy(PC *base, void **rxsig_pc);

static const PCOps armpl_loop_ops = {
    .loop    = pc_loop,
    .destroy = armpl_loop_pc_destroy,
};

PC* armpl_loop_pc_create(const input_t *input, void **rxsig_pc)
{
    ArmplLoopPC *self;
    ArmplLoopPCConfig pc_cfg;
    int conv_len, nfft_conv, h_len, ret;
    const int incx = 1;

    self = (ArmplLoopPC *)malloc(sizeof(*self));
    if (!self) { perror("armpl_loop_pc malloc"); return NULL; }
    memset(self, 0, sizeof(*self));

    self->base.ops   = &armpl_loop_ops;
    self->fast_time  = input->cfg.num_fasttime_samples;
    self->num_pulses = input->cfg.num_pulses;

    pc_cfg.fs_hz            = input->cfg.fs_hz;
    pc_cfg.pulsewidth_s     = input->cfg.pulsewidth_s;
    pc_cfg.sweepbandwidth_hz = input->cfg.sweepbandwidth_hz;
    pc_cfg.use_window       = 1;
    pc_cfg.taylor_nbar      = 30;
    pc_cfg.taylor_sll_db    = 30.0f;

    self->num_pulse_samp = pc_num_pulse_samples(pc_cfg.fs_hz, pc_cfg.pulsewidth_s);
    if (self->num_pulse_samp <= 0) { perror("pc_num_pulse_samples"); return NULL; }

    self->wav = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)self->num_pulse_samp);
    self->h   = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)self->num_pulse_samp);
    if (!self->wav || !self->h) { perror("wav/h malloc"); return NULL; }

    ret = pc_build_lfm_reference(&pc_cfg, self->wav, self->num_pulse_samp);
    if (ret < 0) { perror("pc_build_lfm_reference"); return NULL; }

    ret = pc_build_matched_filter(pc_cfg.use_window, pc_cfg.taylor_nbar, pc_cfg.taylor_sll_db,
                                  self->wav, self->h, self->num_pulse_samp);
    if (ret < 0) { perror("pc_build_matched_filter"); return NULL; }

    h_len    = self->num_pulse_samp;
    conv_len = self->fast_time + h_len - 1;
    nfft_conv = next_pow2(conv_len);
    self->nfft_conv = nfft_conv;

    self->x_pad = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    self->X     = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    self->Y     = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    self->h_pad = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    self->H     = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    if (!self->x_pad || !self->X || !self->Y || !self->h_pad || !self->H) {
        perror("buffers malloc"); return NULL;
    }

    self->plan_x_fwd = fftwf_plan_dft_1d(nfft_conv, self->x_pad, self->X,
                                          FFTW_FORWARD, FFTW_ESTIMATE);
    self->plan_inv   = fftwf_plan_dft_1d(nfft_conv, self->Y, self->x_pad,
                                          FFTW_BACKWARD, FFTW_ESTIMATE);
    self->plan_h_fwd = fftwf_plan_dft_1d(nfft_conv, self->h_pad, self->H,
                                          FFTW_FORWARD, FFTW_ESTIMATE);
    if (!self->plan_x_fwd || !self->plan_inv || !self->plan_h_fwd) {
        perror("plans"); return NULL;
    }

    memset(self->h_pad, 0, sizeof(fftwf_complex) * (size_t)nfft_conv);
    ccopy_(&h_len, self->h, &incx, self->h_pad, &incx);
    fftwf_execute(self->plan_h_fwd);

    *rxsig_pc = (void *)fftwf_malloc(sizeof(fftwf_complex) *
                                     (size_t)self->fast_time * (size_t)self->num_pulses);
    if (!*rxsig_pc) { perror("rxsig_pc malloc"); return NULL; }

    return (PC *)self;
}

void armpl_loop_pc_destroy(PC *base, void **rxsig_pc)
{
    ArmplLoopPC *self = (ArmplLoopPC *)base;

    if (self->wav)       fftwf_free(self->wav);
    if (self->h)         fftwf_free(self->h);
    if (self->plan_h_fwd) fftwf_destroy_plan(self->plan_h_fwd);
    if (self->h_pad)     fftwf_free(self->h_pad);
    if (self->H)         fftwf_free(self->H);
    if (self->plan_x_fwd) fftwf_destroy_plan(self->plan_x_fwd);
    if (self->plan_inv)   fftwf_destroy_plan(self->plan_inv);
    if (self->x_pad)     fftwf_free(self->x_pad);
    if (self->X)         fftwf_free(self->X);
    if (self->Y)         fftwf_free(self->Y);
    if (*rxsig_pc)       fftwf_free(*rxsig_pc);
    if (self)            free(self);
}

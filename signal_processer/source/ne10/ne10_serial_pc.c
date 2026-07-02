#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <NE10.h>
#include <time.h>
#include <stdio.h>

#include "ne10_serial_pc.h"

static float safe_acoshf(float x)
{
    if (x < 1.0f) x = 1.0f;
    return logf(x + sqrtf(x * x - 1.0f));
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

static int pc_build_lfm_reference(const Ne10SerialPCConfig *cfg,
                                  ne10_fft_cpx_float32_t *wav, int num_pulse_samp)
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
        wav[n].r = cosf(phase);
        wav[n].i = sinf(phase);
    }
    return 0;
}

static int build_taylor_window(int L, int nbar, float sll_db, float *w)
{
    if (!w || L <= 0 || nbar <= 0) return -1;
    if (L == 1) { w[0] = 1.0f; return 0; }
    if (nbar == 1) { for (int n = 0; n < L; ++n) w[n] = 1.0f; return 0; }
    if (nbar > L) nbar = L;

    float A = safe_acoshf(powf(10.0f, fabsf(sll_db) / 20.0f)) / (float)M_PI;
    float sigma2 = ((float)nbar * (float)nbar) /
                   (A * A + ((float)nbar - 0.5f) * ((float)nbar - 0.5f));

    float *Fm = (float *)malloc(sizeof(float) * (size_t)(nbar - 1));
    if (!Fm) return -2;

    for (int m = 1; m <= nbar - 1; ++m) {
        float numer = 1.0f, denom = 1.0f;
        for (int n = 1; n <= nbar - 1; ++n) {
            numer *= 1.0f - ((float)(m * m)) /
                            (sigma2 * (A * A + ((float)n - 0.5f) * ((float)n - 0.5f)));
            if (n != m)
                denom *= 1.0f - ((float)(m * m)) / ((float)(n * n));
        }
        float sign = ((m & 1) ? 1.0f : -1.0f);
        Fm[m - 1] = 0.5f * sign * numer / denom;
    }

    for (int n = 0; n < L; ++n) {
        float x = ((float)n - 0.5f * (float)(L - 1)) / (float)L;
        float sum = 1.0f;
        for (int m = 1; m <= nbar - 1; ++m)
            sum += 2.0f * Fm[m - 1] * cosf(2.0f * (float)M_PI * (float)m * x);
        w[n] = sum;
    }

    float maxv = w[0];
    for (int n = 1; n < L; ++n) if (w[n] > maxv) maxv = w[n];
    if (maxv != 0.0f) for (int n = 0; n < L; ++n) w[n] /= maxv;

    free(Fm);
    return 0;
}

static int pc_build_matched_filter(int use_window, int taylor_nbar, float taylor_sll_db,
                                   ne10_fft_cpx_float32_t *wav, ne10_fft_cpx_float32_t *h,
                                   int num_pulse_samp)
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
        h[i].r =  wav[src].r * scale;
        h[i].i = -wav[src].i * scale;
    }

    free(win);
    return 0;
}

static int pc_loop(PC *base, const void *x, void *y, double *time)
{
    struct timespec start, end;
    long sec, nsec;
    clock_gettime(CLOCK_MONOTONIC, &start);

    Ne10SerialPC *self = (Ne10SerialPC *)base;
    const int out_fast_time = self->fast_time - (self->num_pulse_samp - 1);
    const int fasttime_clear_size =
        sizeof(ne10_fft_cpx_float32_t) * (self->nfft_conv - self->fast_time);
    int dst_k;

    if (!x || !y) return -1;

    for (int p = 0; p < self->num_pulses; ++p) {
        memset(self->x_pad + self->fast_time, 0, fasttime_clear_size);
        for (int k = 0; k < self->fast_time; ++k)
            self->x_pad[k] = ((const ne10_fft_cpx_float32_t *)x)[p * self->fast_time + k];

        ne10_fft_c2c_1d_float32_neon(self->X, self->x_pad, self->cfg, 0);

        for (int k = 0; k < self->nfft_conv; ++k) {
            float xr = self->X[k].r, xi = self->X[k].i;
            float hr = self->H[k].r, hi = self->H[k].i;
            self->Y[k].r = xr * hr - xi * hi;
            self->Y[k].i = xr * hi + xi * hr;
        }

        ne10_fft_c2c_1d_float32_neon(self->x_pad, self->Y, self->cfg, 1);

        for (int k = self->num_pulse_samp - 1; k < self->fast_time; ++k) {
            dst_k = k - (self->num_pulse_samp - 1);
            self->pc_pulse_range[p * out_fast_time + dst_k] = self->x_pad[k];
        }
    }

    for (int p = 0; p < self->num_pulses; ++p) {
        for (int r = 0; r < out_fast_time; ++r)
            ((ne10_fft_cpx_float32_t *)y)[r * self->num_pulses + p] =
                self->pc_pulse_range[p * out_fast_time + r];
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = (double)sec + (double)nsec * 1e-9;
    return 0;
}

void ne10_serial_pc_destroy(PC *base, void **rxsig_pc);

static const PCOps ne10_serial_ops = {
    .loop    = pc_loop,
    .destroy = ne10_serial_pc_destroy,
};

PC* ne10_serial_pc_create(const input_t *input, void **rxsig_pc)
{
    Ne10SerialPC *self;
    Ne10SerialPCConfig pc_cfg;
    int conv_len, nfft_conv, h_len, ret;

    self = (Ne10SerialPC *)malloc(sizeof(*self));
    if (!self) { perror("ne10_serial_pc malloc"); return NULL; }
    memset(self, 0, sizeof(*self));

    self->base.ops   = &ne10_serial_ops;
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

    self->wav = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)self->num_pulse_samp);
    self->h   = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)self->num_pulse_samp);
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

    if (ne10_init() != NE10_OK) { perror("ne10_init"); return NULL; }

    self->x_pad = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)nfft_conv);
    self->X     = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)nfft_conv);
    self->Y     = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)nfft_conv);
    self->h_pad = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)nfft_conv);
    self->H     = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)nfft_conv);
    self->cfg   = ne10_fft_alloc_c2c_float32_neon(nfft_conv);
    if (!self->x_pad || !self->X || !self->Y || !self->h_pad || !self->H || !self->cfg) {
        perror("buffers/cfg malloc"); return NULL;
    }

    memset(self->h_pad, 0, sizeof(ne10_fft_cpx_float32_t) * (size_t)nfft_conv);
    for (int i = 0; i < h_len; ++i) self->h_pad[i] = self->h[i];
    ne10_fft_c2c_1d_float32_neon(self->H, self->h_pad, self->cfg, 0);

    int out_fast_time = self->fast_time - (self->num_pulse_samp - 1);
    self->pc_pulse_range = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)self->num_pulses * (size_t)out_fast_time);
    if (!self->pc_pulse_range) { perror("pc_pulse_range malloc"); return NULL; }

    *rxsig_pc = (void *)malloc(sizeof(ne10_fft_cpx_float32_t) *
                                (size_t)self->fast_time * (size_t)self->num_pulses);
    if (!*rxsig_pc) { perror("rxsig_pc malloc"); return NULL; }

    return (PC *)self;
}

void ne10_serial_pc_destroy(PC *base, void **rxsig_pc)
{
    Ne10SerialPC *self = (Ne10SerialPC *)base;

    if (self->wav)      free(self->wav);
    if (self->h)        free(self->h);
    if (self->h_pad)    free(self->h_pad);
    if (self->H)        free(self->H);
    if (self->x_pad)    free(self->x_pad);
    if (self->X)        free(self->X);
    if (self->Y)        free(self->Y);
    if (self->cfg)      ne10_fft_destroy_c2c_float32(self->cfg);
    if (self->pc_pulse_range) free(self->pc_pulse_range);
    if (*rxsig_pc)      free(*rxsig_pc);
    if (self)           free(self);
}

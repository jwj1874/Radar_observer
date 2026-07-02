#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <omp.h>
#include <fftw3.h>
#include <time.h>

#include "fftw_pc.h"

static float safe_acoshf(float x)
{
    if (x < 1.0f) {
        x = 1.0f;
    }
    return logf(x + sqrtf(x * x - 1.0f));
}

static int next_pow2(int x)
{
    int p = 1;
    while (p < x) {
        p <<= 1;
    }
    return p;
}

static int pc_num_pulse_samples(float fs_hz, float pulsewidth_s)
{
    if (fs_hz <= 0.0f || pulsewidth_s <= 0.0f) {
        return -1;
    }

    return (int)lroundf(fs_hz * pulsewidth_s);
}

static int pc_build_lfm_reference(const FftwPCConfig *cfg, fftwf_complex *wav, int num_pulse_samp)
{
    if (!cfg || !wav || num_pulse_samp < 0) {
        return -1;
    }

    if (cfg->fs_hz <= 0.0f || cfg->pulsewidth_s <= 0.0f || cfg->sweepbandwidth_hz <= 0.0f) {
        return -2;
    }

    const float fs = cfg->fs_hz;
    const float T = cfg->pulsewidth_s;
    const float B = cfg->sweepbandwidth_hz;
    const float mu = B / T;

    for (int n = 0; n < num_pulse_samp; ++n) {
        float t = (float)n / fs;
        float phase = (float)M_PI * mu * t * t;
        wav[n][0] = cosf(phase);
        wav[n][1] = sinf(phase);
    }

    return 0;
}

static int build_taylor_window(int L, int nbar, float sll_db, float *w)
{
    if (!w || L <= 0 || nbar <= 0) {
        return -1;
    }

    if (L == 1) {
        w[0] = 1.0f;
        return 0;
    }

    if (nbar == 1) {
        for (int n = 0; n < L; ++n) {
            w[n] = 1.0f;
        }
        return 0;
    }

    if (nbar > L) {
        nbar = L;
    }

    float A = safe_acoshf(powf(10.0f, fabsf(sll_db) / 20.0f)) / (float)M_PI;
    float sigma2 = ((float)nbar * (float)nbar) /
                   (A * A + ((float)nbar - 0.5f) * ((float)nbar - 0.5f));

    float *Fm = (float *)malloc(sizeof(float) * (size_t)(nbar - 1));
    if (!Fm) {
        return -2;
    }

    for (int m = 1; m <= nbar - 1; ++m) {
        float numer = 1.0f;
        float denom = 1.0f;

        for (int n = 1; n <= nbar - 1; ++n) {
            float term1 = 1.0f - ((float)(m * m)) /
                                 (sigma2 * (A * A + ((float)n - 0.5f) * ((float)n - 0.5f)));
            numer *= term1;

            if (n != m) {
                float term2 = 1.0f - ((float)(m * m)) / ((float)(n * n));
                denom *= term2;
            }
        }

        float sign = ((m & 1) ? 1.0f : -1.0f);
        Fm[m - 1] = 0.5f * sign * numer / denom;
    }

    for (int n = 0; n < L; ++n) {
        float x = ((float)n - 0.5f * (float)(L - 1)) / (float)L;
        float sum = 1.0f;

        for (int m = 1; m <= nbar - 1; ++m) {
            sum += 2.0f * Fm[m - 1] * cosf(2.0f * (float)M_PI * (float)m * x);
        }

        w[n] = sum;
    }

    float maxv = w[0];
    for (int n = 1; n < L; ++n) {
        if (w[n] > maxv) {
            maxv = w[n];
        }
    }

    if (maxv != 0.0f) {
        for (int n = 0; n < L; ++n) {
            w[n] /= maxv;
        }
    }

    free(Fm);
    return 0;
}

static int pc_build_matched_filter(int use_window,
                                   int taylor_nbar,
                                   float taylor_sll_db,
                                   fftwf_complex *wav,
                                   fftwf_complex *h,
                                   int num_pulse_samp)
{
    if (!wav || !h || num_pulse_samp <= 0) {
        return -1;
    }

    float *win = NULL;

    if (use_window) {
        win = (float *)malloc(sizeof(float) * (size_t)num_pulse_samp);
        if (!win) {
            return -2;
        }

        if (taylor_nbar <= 0) {
            taylor_nbar = 30;
        }
        if (taylor_sll_db == 0.0f) {
            taylor_sll_db = 30.0f;
        }

        if (build_taylor_window(num_pulse_samp, taylor_nbar, taylor_sll_db, win) < 0) {
            free(win);
            return -3;
        }
    }

    for (int i = 0; i < num_pulse_samp; ++i) {
        int src = num_pulse_samp - 1 - i;
        float scale = use_window ? win[src] : 1.0f;

        h[i][0] =  wav[src][0] * scale;
        h[i][1] = -wav[src][1] * scale;
    }

    free(win);
    return 0;
}

static int pc_loop(PC *base, const void *x, void *y, double *time)
{
    struct timespec start, end;
    long sec, nsec;
    FftwPC *self = (FftwPC *)base;

    clock_gettime(CLOCK_MONOTONIC, &start);

    int h_len = self->num_pulse_samp;
    const int conv_len = self->fast_time + h_len - 1;
    const int out_fast_time = self->fast_time - (self->num_pulse_samp - 1);
    const int nfft_conv = next_pow2(conv_len);
    const float scale = 1.0f / (float)nfft_conv;
    const int fasttime_clear_size = sizeof(fftwf_complex) * (nfft_conv - self->fast_time);
    int tid, dst_k;

    if (!x || !y) {
        return -1;
    }

    #pragma omp parallel for schedule(static) private(tid)
    for (int p = 0; p < self->num_pulses; ++p) {
        tid = omp_get_thread_num();

        memset((self->x_pad[tid] + self->fast_time), 0, fasttime_clear_size);
        for (int k = 0; k < self->fast_time; ++k) {
            self->x_pad[tid][k][0] = ((const fftwf_complex *)x)[p * self->fast_time + k][0];
            self->x_pad[tid][k][1] = ((const fftwf_complex *)x)[p * self->fast_time + k][1];
        }

        fftwf_execute(self->plan_x_fwd[tid]);

        #pragma omp simd
        for (int k = 0; k < nfft_conv; ++k) {
            float xr = self->X[tid][k][0];
            float xi = self->X[tid][k][1];
            float hr = self->H[k][0];
            float hi = self->H[k][1];

            self->Y[tid][k][0] = xr * hr - xi * hi;
            self->Y[tid][k][1] = xr * hi + xi * hr;
        }

        fftwf_execute(self->plan_inv[tid]);

        #pragma omp simd
        for (int k = self->num_pulse_samp - 1; k < self->fast_time; ++k) {
            dst_k = k - (self->num_pulse_samp - 1);
            self->pc_pulse_range[p * out_fast_time + dst_k][0] = self->x_pad[tid][k][0] * scale;
            self->pc_pulse_range[p * out_fast_time + dst_k][1] = self->x_pad[tid][k][1] * scale;
        }
    }

    for (int p = 0; p < self->num_pulses; ++p) {
        for (int r = 0; r < out_fast_time; ++r) {
            ((fftwf_complex *)y)[r * self->num_pulses + p][0] =
                self->pc_pulse_range[p * out_fast_time + r][0];
            ((fftwf_complex *)y)[r * self->num_pulses + p][1] =
                self->pc_pulse_range[p * out_fast_time + r][1];
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = sec + nsec * 1e-9;
    return 0;
}

void fftw_pc_destroy(PC *base, void **rxsig_pc);

static const PCOps fftw_ops = {
    .loop = pc_loop,
    .destroy = fftw_pc_destroy,
};

PC* fftw_pc_create(const input_t *input, void **rxsig_pc)
{
    int conv_len, nfft_conv;
    int ret;
    int h_len;
    FftwPCConfig pc_cfg;
    FftwPC *self;

    self = (FftwPC *)malloc(sizeof(*self));
    if (!self) {
        perror("fftw_pc malloc");
        return NULL;
    }

    self->base.ops = &fftw_ops;
    self->fast_time = input->cfg.num_fasttime_samples;
    self->num_pulses = input->cfg.num_pulses;

    pc_cfg.fs_hz = input->cfg.fs_hz;
    pc_cfg.pulsewidth_s = input->cfg.pulsewidth_s;
    pc_cfg.sweepbandwidth_hz = input->cfg.sweepbandwidth_hz;
    pc_cfg.use_window = 1;
    pc_cfg.taylor_nbar = 30;
    pc_cfg.taylor_sll_db = 30.0f;

    self->num_pulse_samp = pc_num_pulse_samples(pc_cfg.fs_hz, pc_cfg.pulsewidth_s);
    if (self->num_pulse_samp <= 0) {
        perror("pc_num_pulse_samples");
        return NULL;
    }

    self->wav = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)self->num_pulse_samp);
    self->h = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)self->num_pulse_samp);
    if (!self->wav || !self->h) {
        perror("wav / h malloc");
        return NULL;
    }

    ret = pc_build_lfm_reference(&pc_cfg, self->wav, self->num_pulse_samp);
    if (ret < 0) {
        perror("pc_build_lfm_reference");
        return NULL;
    }

    ret = pc_build_matched_filter(pc_cfg.use_window,
                                  pc_cfg.taylor_nbar,
                                  pc_cfg.taylor_sll_db,
                                  self->wav,
                                  self->h,
                                  self->num_pulse_samp);
    if (ret < 0) {
        perror("pc_build_matched_filter");
        return NULL;
    }

    h_len = self->num_pulse_samp;
    conv_len = self->fast_time + h_len - 1;
    nfft_conv = next_pow2(conv_len);

    self->num_threads = omp_get_max_threads();
    if (self->num_threads > MAX_THREADS) {
        self->num_threads = MAX_THREADS;
    }

    for (int t = 0; t < self->num_threads; ++t) {
        self->x_pad[t] = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
        self->X[t] = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
        self->Y[t] = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);

        self->plan_x_fwd[t] = fftwf_plan_dft_1d(nfft_conv, self->x_pad[t], self->X[t],
                                                FFTW_FORWARD, FFTW_ESTIMATE);
        self->plan_inv[t] = fftwf_plan_dft_1d(nfft_conv, self->Y[t], self->x_pad[t],
                                              FFTW_BACKWARD, FFTW_ESTIMATE);
        if (!self->x_pad[t] || !self->X[t] || !self->Y[t] ||
            !self->plan_x_fwd[t] || !self->plan_inv[t]) {
            perror("x_pad / X / Y / plan_x_fwd / plan_inv malloc");
            return NULL;
        }
    }
    omp_set_num_threads(self->num_threads);

    self->h_pad = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    self->H = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    self->plan_h_fwd = fftwf_plan_dft_1d(nfft_conv, self->h_pad, self->H,
                                         FFTW_FORWARD, FFTW_ESTIMATE);
    if (!self->h_pad || !self->H || !self->plan_h_fwd) {
        perror("h_pad / H / plan_h_fwd malloc");
        return NULL;
    }

    memset(self->h_pad, 0, sizeof(fftwf_complex) * (size_t)nfft_conv);
    for (int i = 0; i < h_len; ++i) {
        self->h_pad[i][0] = self->h[i][0];
        self->h_pad[i][1] = self->h[i][1];
    }
    fftwf_execute(self->plan_h_fwd);

    *rxsig_pc = (void *)fftwf_malloc(sizeof(fftwf_complex) *
                                     (size_t)self->fast_time * (size_t)self->num_pulses);
    if (!*rxsig_pc) {
        perror("rxsig_pc malloc");
        return NULL;
    }

    self->pc_pulse_range = (fftwf_complex *)fftwf_malloc(
        sizeof(fftwf_complex) *
        (size_t)self->num_pulses *
        (size_t)(self->fast_time - (self->num_pulse_samp - 1))
    );
    if (!self->pc_pulse_range) {
        perror("pc_pulse_range malloc");
        return NULL;
    }

    return (PC *)self;
}

void fftw_pc_destroy(PC *base, void **rxsig_pc)
{
    FftwPC *self = (FftwPC *)base;

    if (self->wav) fftwf_free(self->wav);
    if (self->h) fftwf_free(self->h);
    if (self->plan_h_fwd) fftwf_destroy_plan(self->plan_h_fwd);
    if (self->h_pad) fftwf_free(self->h_pad);
    if (self->H) fftwf_free(self->H);
    for (int t = 0; t < self->num_threads; ++t) {
        if (self->plan_x_fwd[t]) fftwf_destroy_plan(self->plan_x_fwd[t]);
        if (self->plan_inv[t]) fftwf_destroy_plan(self->plan_inv[t]);
        if (self->x_pad[t]) fftwf_free(self->x_pad[t]);
        if (self->X[t]) fftwf_free(self->X[t]);
        if (self->Y[t]) fftwf_free(self->Y[t]);
    }
    if (*rxsig_pc) {
        fftwf_free(*rxsig_pc);
    }
    if (self->pc_pulse_range) {
        fftwf_free(self->pc_pulse_range);
    }

    if (self) {
        free(self);
    }
}



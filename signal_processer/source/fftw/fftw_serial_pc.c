#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fftw3.h>
#include <time.h>

#include "fftw_serial_pc.h"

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

static int pc_build_lfm_reference(const FftwSerialPCConfig *cfg, fftwf_complex *wav, int num_pulse_samp)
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
        wav[n][0] = cosf(phase);
        wav[n][1] = sinf(phase);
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
    clock_gettime(CLOCK_MONOTONIC, &start);

    FftwSerialPC *self = (FftwSerialPC *)base;
    const int out_fast_time = self->fast_time - (self->num_pulse_samp - 1);
    const float scale = 1.0f / (float)self->nfft_conv;

    if (!x || !y) return -1;

    for (int p = 0; p < self->num_pulses; ++p) {
        fftwf_complex *row = self->x_pad_all + (size_t)p * self->nfft_conv;
        for (int k = 0; k < self->fast_time; ++k) {
            row[k][0] = ((const fftwf_complex *)x)[p * self->fast_time + k][0];
            row[k][1] = ((const fftwf_complex *)x)[p * self->fast_time + k][1];
        }
        memset(row + self->fast_time, 0,
               sizeof(fftwf_complex) * (self->nfft_conv - self->fast_time));
    }

    fftwf_execute(self->plan_x_fwd);

    for (int p = 0; p < self->num_pulses; ++p) {
        fftwf_complex *Xp = self->X_all + (size_t)p * self->nfft_conv;
        fftwf_complex *Yp = self->Y_all + (size_t)p * self->nfft_conv;
        for (int k = 0; k < self->nfft_conv; ++k) {
            float xr = Xp[k][0], xi = Xp[k][1];
            float hr = self->H[k][0], hi = self->H[k][1];
            Yp[k][0] = xr * hr - xi * hi;
            Yp[k][1] = xr * hi + xi * hr;
        }
    }

    fftwf_execute(self->plan_inv);

    for (int p = 0; p < self->num_pulses; ++p) {
        fftwf_complex *row = self->x_pad_all + (size_t)p * self->nfft_conv;
        for (int k = self->num_pulse_samp - 1; k < self->fast_time; ++k) {
            int dst_k = k - (self->num_pulse_samp - 1);
            self->pc_pulse_range[p * out_fast_time + dst_k][0] = row[k][0] * scale;
            self->pc_pulse_range[p * out_fast_time + dst_k][1] = row[k][1] * scale;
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
    *time = (double)sec + (double)nsec * 1e-9;
    return 0;
}

void fftw_serial_pc_destroy(PC *base, void **rxsig_pc);

static const PCOps fftw_serial_ops = {
    .loop    = pc_loop,
    .destroy = fftw_serial_pc_destroy,
};

PC* fftw_serial_pc_create(const input_t *input, void **rxsig_pc)
{
    FftwSerialPC *self;
    FftwSerialPCConfig pc_cfg;
    int conv_len, nfft_conv, h_len, ret;

    self = (FftwSerialPC *)malloc(sizeof(*self));
    if (!self) { perror("fftw_serial_pc malloc"); return NULL; }
    memset(self, 0, sizeof(*self));

    self->base.ops   = &fftw_serial_ops;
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

    size_t batch_sz = (size_t)self->num_pulses * (size_t)nfft_conv;
    self->x_pad_all = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * batch_sz);
    self->X_all     = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * batch_sz);
    self->Y_all     = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * batch_sz);
    self->h_pad     = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    self->H         = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    if (!self->x_pad_all || !self->X_all || !self->Y_all || !self->h_pad || !self->H) {
        perror("batch buffers malloc"); return NULL;
    }

    self->plan_x_fwd = fftwf_plan_many_dft(1, &nfft_conv, self->num_pulses,
                                            self->x_pad_all, NULL, 1, nfft_conv,
                                            self->X_all,     NULL, 1, nfft_conv,
                                            FFTW_FORWARD, FFTW_ESTIMATE);
    self->plan_inv   = fftwf_plan_many_dft(1, &nfft_conv, self->num_pulses,
                                            self->Y_all,     NULL, 1, nfft_conv,
                                            self->x_pad_all, NULL, 1, nfft_conv,
                                            FFTW_BACKWARD, FFTW_ESTIMATE);
    self->plan_h_fwd = fftwf_plan_dft_1d(nfft_conv, self->h_pad, self->H,
                                          FFTW_FORWARD, FFTW_ESTIMATE);
    if (!self->plan_x_fwd || !self->plan_inv || !self->plan_h_fwd) {
        perror("plans"); return NULL;
    }

    memset(self->h_pad, 0, sizeof(fftwf_complex) * (size_t)nfft_conv);
    for (int i = 0; i < h_len; ++i) {
        self->h_pad[i][0] = self->h[i][0];
        self->h_pad[i][1] = self->h[i][1];
    }
    fftwf_execute(self->plan_h_fwd);

    int out_fast_time = self->fast_time - (self->num_pulse_samp - 1);
    self->pc_pulse_range = (fftwf_complex *)fftwf_malloc(
        sizeof(fftwf_complex) * (size_t)self->num_pulses * (size_t)out_fast_time);
    if (!self->pc_pulse_range) { perror("pc_pulse_range malloc"); return NULL; }

    *rxsig_pc = (void *)fftwf_malloc(sizeof(fftwf_complex) *
                                     (size_t)self->fast_time * (size_t)self->num_pulses);
    if (!*rxsig_pc) { perror("rxsig_pc malloc"); return NULL; }

    return (PC *)self;
}

void fftw_serial_pc_destroy(PC *base, void **rxsig_pc)
{
    FftwSerialPC *self = (FftwSerialPC *)base;

    if (self->wav)       fftwf_free(self->wav);
    if (self->h)         fftwf_free(self->h);
    if (self->plan_h_fwd) fftwf_destroy_plan(self->plan_h_fwd);
    if (self->h_pad)     fftwf_free(self->h_pad);
    if (self->H)         fftwf_free(self->H);
    if (self->plan_x_fwd) fftwf_destroy_plan(self->plan_x_fwd);
    if (self->plan_inv)   fftwf_destroy_plan(self->plan_inv);
    if (self->x_pad_all) fftwf_free(self->x_pad_all);
    if (self->X_all)     fftwf_free(self->X_all);
    if (self->Y_all)     fftwf_free(self->Y_all);
    if (self->pc_pulse_range) fftwf_free(self->pc_pulse_range);
    if (*rxsig_pc)       fftwf_free(*rxsig_pc);
    if (self)            free(self);
}

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <armpl.h>
#include <omp.h>
#include <time.h>

#include "armpl_pc.h"

static double safe_acosh(double x)
{
    if (x < 1.0) {
        x = 1.0;
    }
    return log(x + sqrt(x * x - 1.0));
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

static int pc_build_lfm_reference(const ArmplPCConfig *cfg, fftwf_complex *wav, int num_pulse_samp)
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
        wav[n] = cosf(phase) + sinf(phase) * I;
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

    double A = safe_acosh(pow(10.0, fabs((double)sll_db) / 20.0)) / (double)M_PI;
    double sigma2 = ((double)nbar * (double)nbar) / (A * A + ((double)nbar - 0.5) * ((double)nbar - 0.5));

    double *Fm = (double *)malloc(sizeof(double) * (size_t)(nbar - 1));
    if (!Fm) {
        return -2;
    }

    for (int m = 1; m <= nbar - 1; ++m) {
        double numer = 1.0;
        double denom = 1.0;
        for (int n = 1; n <= nbar - 1; ++n) {
            numer *= 1.0 - (double)(m * m) / (sigma2 * (A * A + ((double)n - 0.5) * ((double)n - 0.5)));
            if (n != m) {
                denom *= 1.0 - (double)(m * m) / (double)(n * n);
            }
        }

        double sign = ((m & 1) ? 1.0 : -1.0);
        Fm[m - 1] = 0.5 * sign * numer / denom;
    }

    for (int n = 0; n < L; ++n) {
        double x = ((double)n - 0.5 * (double)(L - 1)) / (double)L;
        double sum = 1.0;

        for (int m = 1; m <= nbar - 1; ++m) {
            sum += 2.0 * Fm[m - 1] * cos(2.0 * (double)M_PI * (double)m * x);
        }

        w[n] = (float)sum;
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
            taylor_nbar = 30; /* Match the MATLAB code. */
        }
        if (taylor_sll_db == 0.0f) {
            taylor_sll_db = 30.0f; /* Default sidelobe level context for 2-arg taylorwin. */
        }

        if (build_taylor_window(num_pulse_samp, taylor_nbar, taylor_sll_db, win) < 0) {
            free(win);
            return -3;
        }
    }

    for (int i = 0; i < num_pulse_samp; ++i) {
        int src = num_pulse_samp - 1 - i;
        float scale = use_window ? win[src] : 1.0f;
        /* conj(pls .* win) then fliplr */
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
    
    ArmplPC *self = (ArmplPC *)base;
    int h_len = self->num_pulse_samp;
    const int conv_len = self->fast_time + h_len - 1;
    const int out_fast_time = self->fast_time - (self->num_pulse_samp - 1);
    const int nfft_conv = next_pow2(conv_len);
    const float scale = 1.0f / (float)nfft_conv;
    const int incx = 1;
    const int fasttime_clear_size = sizeof(fftwf_complex) * (nfft_conv - self->fast_time);
    int tid, dst_k;
    
    if (!x || !y) {
        return -1;
    }

    #pragma omp parallel for schedule(static) private(tid)
    for (int p = 0; p < self->num_pulses; ++p) {
        tid = omp_get_thread_num();

        memset((self->x_pad[tid] + self->fast_time), 0, fasttime_clear_size);
        ccopy_(&self->fast_time, &((fftwf_complex *)x)[p * self->fast_time], &incx, self->x_pad[tid], &incx);

        fftwf_execute(self->plan_x_fwd[tid]);

        #pragma omp simd
        for (int k = 0; k < nfft_conv; k++) {
            self->Y[tid][k] = self->X[tid][k] * self->H[k];
        }

        fftwf_execute(self->plan_inv[tid]);

        #pragma omp simd
        for (int k = (self->num_pulse_samp - 1); k < self->fast_time; ++k) {
            dst_k = k - (self->num_pulse_samp - 1);
            self->pc_pulse_range[p * out_fast_time + dst_k] = self->x_pad[tid][k] * scale;
        }
    }

    {
        char ordering = 'R';  // row-major
        char trans    = 'T';  // transpose

        int rows = self->num_pulses;
        int cols = out_fast_time;

        int lda = out_fast_time;  // input [pulse][range]
        int ldb = self->num_pulses;     // output [range][pulse]

        complex float alpha = 1.0f + 0.0f * I;

        comatcopy(
            ordering,
            trans,
            rows,
            cols,
            alpha,
            self->pc_pulse_range,
            lda,
            y,
            ldb
        );
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = sec + nsec * 1e-9;
    return 0;
}

void armpl_pc_destroy(PC *base, void **rxsig_pc);

static const PCOps armpl_ops = {
    .loop = pc_loop,
    .destroy = armpl_pc_destroy,
};

PC* armpl_pc_create(const input_t *input, void **rxsig_pc)
{
    int conv_len, nfft_conv;
    int ret;
    int h_len;
    const int incx = 1;
    ArmplPCConfig pc_cfg;
    ArmplPC *self;

    self = (ArmplPC *)malloc(sizeof(*self));
    if (!self)
    {
        perror("armpl_pc malloc");
        return NULL;
    }

    self->base.ops = &armpl_ops;   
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
    
    for (int t = 0; t < self->num_threads; t++) {
        self->x_pad[t] = fftwf_malloc(sizeof(fftwf_complex) * nfft_conv);
        self->X[t] = fftwf_malloc(sizeof(fftwf_complex) * nfft_conv);
        self->Y[t] = fftwf_malloc(sizeof(fftwf_complex) * nfft_conv);

        self->plan_x_fwd[t] = fftwf_plan_dft_1d(nfft_conv, self->x_pad[t], self->X[t], FFTW_FORWARD, FFTW_ESTIMATE);
        self->plan_inv[t] = fftwf_plan_dft_1d(nfft_conv, self->Y[t], self->x_pad[t], FFTW_BACKWARD, FFTW_ESTIMATE);
        if (!self->x_pad[t] || !self->X[t] || !self->Y[t] || !self->plan_x_fwd[t] || !self->plan_inv[t]) {
            perror("x_pad / X / Y / plan_x_fwd / plan_inv malloc");
            return NULL;
        }
    }
    omp_set_num_threads(self->num_threads);

    self->h_pad = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    self->H = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)nfft_conv);
    self->plan_h_fwd = fftwf_plan_dft_1d(nfft_conv, self->h_pad, self->H, FFTW_FORWARD, FFTW_ESTIMATE);
    if (!self->h_pad || !self->H || !self->plan_h_fwd) {
        perror("h_pad / H / plan_h_fwd malloc");
        return NULL;
    }

    memset(self->h_pad, 0, sizeof(fftwf_complex) * nfft_conv);
    ccopy_(&h_len, self->h, &incx, self->h_pad, &incx);
    fftwf_execute(self->plan_h_fwd);

    *rxsig_pc = (void *)fftwf_malloc(sizeof(fftwf_complex) * 
                                    (size_t)self->fast_time * (size_t)self->num_pulses);
    if(!*rxsig_pc) {
        perror("rxsig_pc malloc");
        return NULL;
    }

    self->pc_pulse_range = fftwf_malloc(sizeof(fftwf_complex) * self->num_pulses * (self->fast_time - (self->num_pulse_samp - 1)));
    if(!self->pc_pulse_range) {
        perror("pc_pulse_range malloc");
        return NULL;
    }

    return (PC *)(self);
}

void armpl_pc_destroy(PC *base, void **rxsig_pc)
{
    ArmplPC *self = (ArmplPC *)(base);
    
    if (self->wav) fftwf_free(self->wav);
    if (self->h) fftwf_free(self->h);
    if (self->plan_h_fwd) fftwf_destroy_plan(self->plan_h_fwd);
    if (self->h_pad) fftwf_free(self->h_pad);
    if (self->H) fftwf_free(self->H);
    for (int t = 0; t < self->num_threads; t++) {
        if (self->plan_x_fwd[t]) fftwf_destroy_plan(self->plan_x_fwd[t]);
        if (self->plan_inv[t])   fftwf_destroy_plan(self->plan_inv[t]);
        if (self->x_pad[t]) fftwf_free(self->x_pad[t]);
        if (self->X[t])     fftwf_free(self->X[t]);
        if (self->Y[t])     fftwf_free(self->Y[t]);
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

#ifdef UNIT_TEST
#include "test_armpl_pc.h"

void TEST_ARMPL_PC_SAFE_ACOSHF_UNDER_ONE()
{
    TEST_ASSERT(fabs(safe_acosh(5.0) - 2.29243) < EPS);
}

void TEST_ARMPL_PC_SAFE_ACOSHF_OVER_ONE()
{
    TEST_ASSERT(fabs(safe_acosh(0.0) - 0.0) < EPS);
}

void TEST_ARMPL_PC_NEXT_POW2_ONE()
{
    TEST_ASSERT(next_pow2(1) == 1);
}

void TEST_ARMPL_PC_NEXT_POW2_INPUT_POW2()
{
    TEST_ASSERT(next_pow2(4) == 4);
}

void TEST_ARMPL_PC_NEXT_POW2_INPUT_NON_POW2()
{
    TEST_ASSERT(next_pow2(1001) == 1024);
}

void TEST_ARMPL_PC_PC_NUM_PULSE_SAMPLES_FS_HZ_ZERO()
{
    TEST_ASSERT(pc_num_pulse_samples(0.0f, 1.00E-06f) == -1);
}

void TEST_ARMPL_PC_PC_NUM_PULSE_SAMPLES_PULSEWIDTH_S_ZERO()
{
    TEST_ASSERT(pc_num_pulse_samples(10000000.0f, 0.0f) == -1);
}

void TEST_ARMPL_PC_PC_NUM_PULSE_SAMPLES()
{
    TEST_ASSERT(pc_num_pulse_samples(10000000.0f, 1.00E-06f) == 10);
}

void TEST_ARMPL_PC_BUILD_TAYLOR_WINDOW()
{
    float answer_w[] = {0.40400f, 0.69608f, 1.02498f, 1.30427f, 1.46476f, 1.46476f, 1.30427f, 1.02498f, 0.69608f, 0.40400f};
    int w_len = sizeof(answer_w) / sizeof(answer_w[0]);
    float *w = calloc(w_len, sizeof(float));
    int i = 0;

    // (window_len, num_of_sidelobe, level_of_sidelobe, window_array)
    build_taylor_window(w_len, 30, -30, w);
    TEST_ASSERT_FOR(i, w_len, (fabsf(w[i] - answer_w[i]) < EPS));
    free(w);
}

void TEST_ARMPL_PC_BUILD_TAYLOR_WINDOW_L_ONE()
{
    int w_len = 1;
    float *w = calloc(w_len, sizeof(float));

    // (window_len, num_of_sidelobe, level_of_sidelobe, window_array)
    build_taylor_window(w_len, 30, -30, w);
    TEST_ASSERT(fabsf(w[0] - 1.0f) < EPS);
    free(w);
}

void TEST_ARMPL_PC_BUILD_TAYLOR_WINDOW_NBAR_ONE()
{
    float answer_w[] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    int w_len = sizeof(answer_w) / sizeof(answer_w[0]);
    float *w = calloc(w_len, sizeof(float));
    int i = 0;

    // (window_len, num_of_sidelobe, level_of_sidelobe, window_array)
    build_taylor_window(w_len, 1, -30, w);
    TEST_ASSERT_FOR(i, w_len, (fabsf(w[i] - answer_w[i]) < EPS));
    free(w);
}

void TEST_ARMPL_PC_BUILD_TAYLOR_WINDOW_WRONG_VALUE()
{
    // (window_len, num_of_sidelobe, level_of_sidelobe, window_array)
    TEST_ASSERT(build_taylor_window(0, 0, -30, NULL) == -1);
}

#endif

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <armpl.h>
#include <time.h>
#include <omp.h>

#include "armpl_mtd.h"

static void mtd_zero_result(mtd_result_t *result)
{
    if (!result) return;

    result->range_bins = 0;
    result->nfft = 0;
}

static int mtd_validate_input(int range_bins, int num_pulses, int nfft, float prf, float fc, float c)
{
    if (range_bins <= 0 || num_pulses <= 0 || nfft <= 0)
        return -1;

    if (prf <= 0.0f || fc <= 0.0f || c <= 0.0f)
        return -2;

    if (nfft < num_pulses)
        return -3;

    if ((nfft % 2) != 0)
        return -4;

    return 0;
}

static void build_hamming_window(int n, float *win)
{
    if (n == 1) {
        win[0] = 1.0f;
        return;
    }

    for (int i = 0; i < n; i++) {
        win[i] = 0.54f - 0.46f * cosf(2.0f * (float)M_PI * (float)i / (float)(n - 1));
    }
}

static void mtd_free_thread_resources(fftwf_complex **thread_in, fftwf_complex **thread_out, fftwf_plan *thread_plan, int num_threads)
{
    if (thread_plan) {
        for (int t = 0; t < num_threads; ++t) {
            if (thread_plan[t]) {
                fftwf_destroy_plan(thread_plan[t]);
                thread_plan[t] = NULL;
            }
        }

        free(thread_plan);
        thread_plan = NULL;
    }

    if (thread_in) {
        for (int t = 0; t < num_threads; ++t) {
            if (thread_in[t]) {
                fftwf_free(thread_in[t]);
                thread_in[t] = NULL;
            }
        }

        free(thread_in);
        thread_in = NULL;
    }

    if (thread_out) {
        for (int t = 0; t < num_threads; ++t) {
            if (thread_out[t]) {
                fftwf_free(thread_out[t]);
                thread_out[t] = NULL;
            }
        }

        free(thread_out);
        thread_out = NULL;
    }

    num_threads = 0;
}

static int mtd_loop(MTD *base,
             const void *x,
             mtd_result_t *result,
             double *time)
{
    struct timespec start, end;
    long sec, nsec;
    ArmplMTD *self = (ArmplMTD *)base;

    if (!x || !result || !result->doppler_map || !time)
        return -1;

    clock_gettime(CLOCK_MONOTONIC, &start);

    mtd_zero_result(result);

    result->range_bins = self->range_bins;
    result->nfft = self->nfft;

    const fftwf_complex *src = (const fftwf_complex *)x;
    fftwf_complex *doppler_map = (fftwf_complex *)result->doppler_map;

    #pragma omp parallel for schedule(static)
    for (int r = 0; r < self->range_bins; ++r) {
        int tid = omp_get_thread_num();

        const fftwf_complex *src_row =
            src + (size_t)r * (size_t)self->nfft;

        fftwf_complex *local_in = self->thread_in[tid];
        fftwf_complex *local_out = self->thread_out[tid];

        #pragma omp simd
        for (int k = 0; k < self->nfft; ++k) {
            local_in[k] = src_row[k] * self->win[k];
        }

        fftwf_execute(self->thread_plan[tid]);

        int half = self->nfft / 2;

        fftwf_complex *dst_row =
            doppler_map + (size_t)r * (size_t)self->nfft;

        #pragma omp simd
        for (int k = 0; k < half; ++k) {
            dst_row[k] = local_out[k + half];
            dst_row[k + half] = local_out[k];
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);

    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = (double)sec + (double)nsec * 1e-9;
    return 0;
}

void armpl_mtd_destroy(MTD *base, mtd_result_t *result);

static const MTDOps armpl_ops = {
    .loop = mtd_loop,
    .destroy = armpl_mtd_destroy,
};

MTD* armpl_mtd_create(const input_t *input, mtd_result_t *result)
{
    int ret;
    float lambda;
    ArmplMTD *self;
    
    if (!input || !result) {
        perror("input / result");
        return NULL;
    }

    self = (ArmplMTD *)malloc(sizeof(*self));
    if (!self) {
        perror("armpl_mtd malloc");
        return NULL;
    }

    self->base.ops = &armpl_ops;
    self->range_bins = input->cfg.num_fasttime_samples;
    self->num_pulses = input->cfg.num_pulses;
    self->nfft = input->cfg.num_pulses;
    self->prf = input->cfg.prf_hz;
    self->fc = input->cfg.fc_hz;
    self->c = input->cfg.c_mps;
    lambda = self->c / self->fc;

    ret = mtd_validate_input(self->range_bins, self->num_pulses, self->nfft, self->prf, self->fc, self->c);
    if (ret < 0) {
        perror("mtd_validate_input");
        return NULL;
    }

    self->win = (float *)malloc(sizeof(float) * (size_t)self->num_pulses);
    if (!self->win) {
        perror("win malloc");
        return NULL;
    }

    build_hamming_window(self->num_pulses, self->win);

    self->num_threads = omp_get_max_threads();
    self->thread_in = (fftwf_complex **)calloc((size_t)self->num_threads, sizeof(fftwf_complex *));
    self->thread_out = (fftwf_complex **)calloc((size_t)self->num_threads, sizeof(fftwf_complex *));
    self->thread_plan = (fftwf_plan *)calloc((size_t)self->num_threads, sizeof(fftwf_plan));
    if (!self->thread_in || !self->thread_out || !self->thread_plan) {
        perror("thread_in / thread_out / thread_plan");
        return NULL;
    }

    for (int t = 0; t < self->num_threads; ++t) {
        self->thread_in[t] = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)self->nfft);
        self->thread_out[t] = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * (size_t)self->nfft);

        if (!self->thread_in[t] || !self->thread_out[t]) {
            perror("thread_in / thread_out");
            return NULL;
        }

        self->thread_plan[t] = fftwf_plan_dft_1d(
            self->nfft,
            self->thread_in[t],
            self->thread_out[t],
            FFTW_FORWARD,
            FFTW_MEASURE
        );

        if (!self->thread_plan[t]) {
            perror("thread_plan");
            return NULL;
        }
    }

    result->doppler_map = (void *)fftwf_malloc(
        sizeof(fftwf_complex) * (size_t)self->range_bins * (size_t)self->nfft
    );
    result->fd_axis = (float *)malloc(sizeof(float) * (size_t)self->nfft);
    result->vel_axis = (float *)malloc(sizeof(float) * (size_t)self->nfft);
    if (!result->doppler_map || !result->fd_axis || !result->vel_axis) {
        perror("doppler_map / fd_axis / vel_axis malloc");
        return NULL;
    }

    result->range_bins = self->range_bins;
    result->nfft = self->nfft;
    for (int k = 0; k < self->nfft; k++) {
        result->fd_axis[k] =
            ((float)k - (float)(self->nfft / 2)) * (self->prf / (float)self->nfft);
        result->vel_axis[k] = result->fd_axis[k] * lambda / 2.0f;
    }

    return (MTD *)self;
}

void armpl_mtd_destroy(MTD *base, mtd_result_t *result)
{
    ArmplMTD *self = (ArmplMTD *)(base);

    mtd_free_thread_resources(self->thread_in, self->thread_out, self->thread_plan, self->num_threads);

    if (self->win) {
        free(self->win);
        self->win = NULL;
    }

    if (result) {
        if (result->doppler_map) {
            fftwf_free(result->doppler_map);
            result->doppler_map = NULL;
        }

        if (result->fd_axis) {
            free(result->fd_axis);
            result->fd_axis = NULL;
        }

        if (result->vel_axis) {
            free(result->vel_axis);
            result->vel_axis = NULL;
        }

        result->range_bins = 0;
        result->nfft = 0;
    }

    if (self) {
        free(self);
    }
}

#ifdef UNIT_TEST
#include "test_armpl_mtd.h"

void TEST_ARMPL_MTD_MTD_VALIDATE_INPUT_ALL_VAILD()
{
    TEST_ASSERT(mtd_validate_input(1001, 512, 512, 1e4f, 10e9f, 299792458.0f) == 0);
}

void TEST_ARMPL_MTD_MTD_VALIDATE_INPUT_SIZE_NON_VAILD()
{
    TEST_ASSERT(mtd_validate_input(0, 0, 0, 1e4f, 10e9f, 299792458.0f) == -1);
}

void TEST_ARMPL_MTD_MTD_VALIDATE_INPUT_VALUE_NON_VAILD()
{
    TEST_ASSERT(mtd_validate_input(1001, 512, 512, 0.0f, 0.0f, 0.0f) == -2);
}

void TEST_ARMPL_MTD_MTD_VALIDATE_INPUT_NFFT_SIZE_NON_VAILD()
{
    TEST_ASSERT(mtd_validate_input(1001, 512, 256, 1e4f, 10e9f, 299792458.0f) == -3);
}

void TEST_ARMPL_MTD_MTD_VALIDATE_INPUT_NFFT_EVEN_NON_VAILD()
{
    TEST_ASSERT(mtd_validate_input(1001, 512, 515, 1e4f, 10e9f, 299792458.0f) == -4);
}

void TEST_ARMPL_MTD_BUILD_HAMMING_WINDOW()
{
    float answer_w[] = {0.08000f, 0.18762f, 0.46012f, 0.77000f, 0.97226f, 0.97226f, 0.77000f, 0.46012f, 0.18762f, 0.08000f};
    int w_len = sizeof(answer_w) / sizeof(answer_w[0]);
    float *w = calloc(w_len, sizeof(float));
    int i = 0;

    // (window_len, num_of_sidelobe, level_of_sidelobe, window_array)
    build_hamming_window(w_len, w);
    TEST_ASSERT_FOR(i, w_len, (fabsf(w[i] - answer_w[i]) < EPS));
    free(w);
}

void TEST_ARMPL_MTD_BUILD_HAMMING_WINDOW_N_ONE()
{
    int w_len = 1;
    float *w = calloc(w_len, sizeof(float));

    // (window_len, num_of_sidelobe, level_of_sidelobe, window_array)
    build_hamming_window(w_len, w);
    TEST_ASSERT(fabsf(w[0] - 1.0f) < EPS);
    free(w);
}

#endif

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <NE10.h>
#include <time.h>
#include <omp.h>

#include "ne10_mtd.h"

#ifndef M_PI
#define M_PI 3.1415927f
#endif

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

static void mtd_free_thread_resources(ne10_fft_cpx_float32_t **thread_in,
                                      ne10_fft_cpx_float32_t **thread_out,
                                      ne10_fft_cfg_float32_t *thread_cfg,
                                      int num_threads)
{
    if (thread_cfg) {
        for (int t = 0; t < num_threads; ++t) {
            if (thread_cfg[t]) {
                ne10_fft_destroy_c2c_float32(thread_cfg[t]);
            }
        }
        free(thread_cfg);
    }

    if (thread_in) {
        for (int t = 0; t < num_threads; ++t) {
            free(thread_in[t]);
        }
        free(thread_in);
    }

    if (thread_out) {
        for (int t = 0; t < num_threads; ++t) {
            free(thread_out[t]);
        }
        free(thread_out);
    }
}

static int mtd_loop(MTD *base, const void *x, mtd_result_t *result, double *time)
{
    struct timespec start, end;
    long sec, nsec;
    Ne10MTD *self = (Ne10MTD *)base;
    float lambda;
    const ne10_fft_cpx_float32_t *src;
    ne10_fft_cpx_float32_t *doppler_map;
    int half;

    if (!x || !result || !result->doppler_map || !time)
        return -1;

    clock_gettime(CLOCK_MONOTONIC, &start);

    mtd_zero_result(result);
    lambda = self->c / self->fc;
    result->range_bins = self->range_bins;
    result->nfft = self->nfft;
    src = (const ne10_fft_cpx_float32_t *)x;
    doppler_map = (ne10_fft_cpx_float32_t *)result->doppler_map;
    half = self->nfft / 2;

    #pragma omp parallel for schedule(static)
    for (int r = 0; r < self->range_bins; ++r) {
        int tid = omp_get_thread_num();
        const ne10_fft_cpx_float32_t *src_row =
            src + (size_t)r * (size_t)self->nfft;
        ne10_fft_cpx_float32_t *local_in = self->thread_in[tid];
        ne10_fft_cpx_float32_t *local_out = self->thread_out[tid];
        ne10_fft_cpx_float32_t *dst_row =
            doppler_map + (size_t)r * (size_t)self->nfft;

        for (int k = 0; k < self->nfft; ++k) {
            local_in[k].r = src_row[k].r * self->win[k];
            local_in[k].i = src_row[k].i * self->win[k];
        }

        ne10_fft_c2c_1d_float32(local_out, local_in, self->thread_cfg[tid], 0);

        for (int k = 0; k < half; ++k) {
            dst_row[k] = local_out[k + half];
            dst_row[k + half] = local_out[k];
        }
    }

    for (int k = 0; k < self->nfft; k++) {
        result->fd_axis[k] = ((float)k - (float)(self->nfft / 2)) * (self->prf / (float)self->nfft);
        result->vel_axis[k] = result->fd_axis[k] * lambda / 2.0f;
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = sec + nsec * 1e-9;
    return 0;
}

void ne10_mtd_destroy(MTD *base, mtd_result_t *result);

static const MTDOps ne10_ops = {
    .loop = mtd_loop,
    .destroy = ne10_mtd_destroy,
};

MTD* ne10_mtd_create(const input_t *input, mtd_result_t *result)
{
    int ret;
    float lambda;
    Ne10MTD *self;

    if (!input || !result) {
        perror("input / result");
        return NULL;
    }
    result->doppler_map = NULL;
    result->fd_axis = NULL;
    result->vel_axis = NULL;
    result->range_bins = 0;
    result->nfft = 0;

    self = (Ne10MTD *)calloc(1, sizeof(*self));
    if (!self) {
        perror("ne10_mtd malloc");
        return NULL;
    }

    self->base.ops = &ne10_ops;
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
    self->thread_in = (ne10_fft_cpx_float32_t **)calloc((size_t)self->num_threads, sizeof(ne10_fft_cpx_float32_t *));
    self->thread_out = (ne10_fft_cpx_float32_t **)calloc((size_t)self->num_threads, sizeof(ne10_fft_cpx_float32_t *));
    self->thread_cfg = (ne10_fft_cfg_float32_t *)calloc((size_t)self->num_threads, sizeof(ne10_fft_cfg_float32_t));
    if (!self->thread_in || !self->thread_out || !self->thread_cfg) {
        perror("thread_in / thread_out / thread_cfg");
        return NULL;
    }

    for (int t = 0; t < self->num_threads; ++t) {
        self->thread_in[t] = (ne10_fft_cpx_float32_t *)malloc(sizeof(ne10_fft_cpx_float32_t) * (size_t)self->nfft);
        self->thread_out[t] = (ne10_fft_cpx_float32_t *)malloc(sizeof(ne10_fft_cpx_float32_t) * (size_t)self->nfft);
        self->thread_cfg[t] = ne10_fft_alloc_c2c_float32(self->nfft);

        if (!self->thread_in[t] || !self->thread_out[t] || !self->thread_cfg[t]) {
            perror("thread_in / thread_out / thread_cfg malloc");
            return NULL;
        }
    }

    result->doppler_map = (void *)malloc(sizeof(ne10_fft_cpx_float32_t) * (size_t)self->range_bins * (size_t)self->nfft);
    result->fd_axis = (float *)malloc(sizeof(float) * (size_t)self->nfft);
    result->vel_axis = (float *)malloc(sizeof(float) * (size_t)self->nfft);
    if (!result->doppler_map || !result->fd_axis || !result->vel_axis) {
        perror("doppler_map / fd_axis / vel_axis malloc");
        return NULL;
    }

    result->range_bins = self->range_bins;
    result->nfft = self->nfft;
    for (int k = 0; k < self->nfft; k++) {
        result->fd_axis[k] = ((float)k - (float)(self->nfft / 2)) * (self->prf / (float)self->nfft);
        result->vel_axis[k] = result->fd_axis[k] * lambda / 2.0f;
    }

    return (MTD *)self;
}

void ne10_mtd_destroy(MTD *base, mtd_result_t *result)
{
    Ne10MTD *self = (Ne10MTD *)base;

    if (self) {
        if (self->win) free(self->win);
        mtd_free_thread_resources(self->thread_in, self->thread_out, self->thread_cfg, self->num_threads);
    }

    if (result) {
        if (result->doppler_map) {
            free(result->doppler_map);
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

    free(self);
}

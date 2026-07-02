#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <NE10.h>
#include <time.h>
#include <stdio.h>

#include "ne10_serial_mtd.h"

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
    if (range_bins <= 0 || num_pulses <= 0 || nfft <= 0) return -1;
    if (prf <= 0.0f || fc <= 0.0f || c <= 0.0f) return -2;
    if (nfft < num_pulses) return -3;
    if ((nfft % 2) != 0) return -4;
    return 0;
}

static void build_hamming_window(int n, float *win)
{
    if (n == 1) { win[0] = 1.0f; return; }
    for (int i = 0; i < n; i++)
        win[i] = 0.54f - 0.46f * cosf(2.0f * (float)M_PI * (float)i / (float)(n - 1));
}

static int mtd_loop(MTD *base, const void *x, mtd_result_t *result, double *time)
{
    struct timespec start, end;
    long sec, nsec;
    Ne10SerialMTD *self = (Ne10SerialMTD *)base;
    const ne10_fft_cpx_float32_t *src;
    ne10_fft_cpx_float32_t *doppler_map;
    int half;

    if (!x || !result || !result->doppler_map || !time) return -1;

    clock_gettime(CLOCK_MONOTONIC, &start);

    mtd_zero_result(result);
    result->range_bins = self->range_bins;
    result->nfft = self->nfft;
    src = (const ne10_fft_cpx_float32_t *)x;
    doppler_map = (ne10_fft_cpx_float32_t *)result->doppler_map;
    half = self->nfft / 2;

    for (int r = 0; r < self->range_bins; ++r) {
        const ne10_fft_cpx_float32_t *src_row = src + (size_t)r * self->nfft;
        ne10_fft_cpx_float32_t *dst_row = doppler_map + (size_t)r * self->nfft;

        for (int k = 0; k < self->nfft; ++k) {
            self->in[k].r = src_row[k].r * self->win[k];
            self->in[k].i = src_row[k].i * self->win[k];
        }

        ne10_fft_c2c_1d_float32(self->out, self->in, self->cfg, 0);

        for (int k = 0; k < half; ++k) {
            dst_row[k]        = self->out[k + half];
            dst_row[k + half] = self->out[k];
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = (double)sec + (double)nsec * 1e-9;
    return 0;
}

void ne10_serial_mtd_destroy(MTD *base, mtd_result_t *result);

static const MTDOps ne10_serial_ops = {
    .loop    = mtd_loop,
    .destroy = ne10_serial_mtd_destroy,
};

MTD* ne10_serial_mtd_create(const input_t *input, mtd_result_t *result)
{
    int ret;
    float lambda;
    Ne10SerialMTD *self;

    if (!input || !result) { perror("input / result"); return NULL; }
    result->doppler_map = NULL;
    result->fd_axis = NULL;
    result->vel_axis = NULL;
    result->range_bins = 0;
    result->nfft = 0;

    self = (Ne10SerialMTD *)calloc(1, sizeof(*self));
    if (!self) { perror("ne10_serial_mtd malloc"); return NULL; }

    self->base.ops   = &ne10_serial_ops;
    self->range_bins = input->cfg.num_fasttime_samples;
    self->num_pulses = input->cfg.num_pulses;
    self->nfft       = input->cfg.num_pulses;
    self->prf        = input->cfg.prf_hz;
    self->fc         = input->cfg.fc_hz;
    self->c          = input->cfg.c_mps;
    lambda = self->c / self->fc;

    ret = mtd_validate_input(self->range_bins, self->num_pulses, self->nfft,
                              self->prf, self->fc, self->c);
    if (ret < 0) { perror("mtd_validate_input"); return NULL; }

    self->win = (float *)malloc(sizeof(float) * (size_t)self->nfft);
    if (!self->win) { perror("win malloc"); return NULL; }
    build_hamming_window(self->nfft, self->win);

    if (ne10_init() != NE10_OK) { perror("ne10_init"); return NULL; }

    self->in  = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)self->nfft);
    self->out = (ne10_fft_cpx_float32_t *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)self->nfft);
    self->cfg = ne10_fft_alloc_c2c_float32(self->nfft);
    if (!self->in || !self->out || !self->cfg) { perror("in/out/cfg malloc"); return NULL; }

    result->doppler_map = (void *)malloc(
        sizeof(ne10_fft_cpx_float32_t) * (size_t)self->range_bins * (size_t)self->nfft);
    result->fd_axis  = (float *)malloc(sizeof(float) * (size_t)self->nfft);
    result->vel_axis = (float *)malloc(sizeof(float) * (size_t)self->nfft);
    if (!result->doppler_map || !result->fd_axis || !result->vel_axis) {
        perror("doppler_map/fd_axis/vel_axis malloc"); return NULL;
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

void ne10_serial_mtd_destroy(MTD *base, mtd_result_t *result)
{
    Ne10SerialMTD *self = (Ne10SerialMTD *)base;

    if (self) {
        if (self->win) free(self->win);
        if (self->in)  free(self->in);
        if (self->out) free(self->out);
        if (self->cfg) ne10_fft_destroy_c2c_float32(self->cfg);
        free(self);
    }

    if (result) {
        if (result->doppler_map) { free(result->doppler_map); result->doppler_map = NULL; }
        if (result->fd_axis)     { free(result->fd_axis);     result->fd_axis = NULL; }
        if (result->vel_axis)    { free(result->vel_axis);    result->vel_axis = NULL; }
        result->range_bins = 0;
        result->nfft = 0;
    }
}

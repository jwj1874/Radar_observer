#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fftw3.h>
#include <time.h>

#include "fftw_serial_mtd.h"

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
    FftwSerialMTD *self = (FftwSerialMTD *)base;

    if (!x || !result || !result->doppler_map || !time) return -1;

    clock_gettime(CLOCK_MONOTONIC, &start);

    mtd_zero_result(result);
    result->range_bins = self->range_bins;
    result->nfft = self->nfft;

    const fftwf_complex *src = (const fftwf_complex *)x;
    fftwf_complex *doppler_map = (fftwf_complex *)result->doppler_map;

    for (int r = 0; r < self->range_bins; ++r) {
        const fftwf_complex *src_row = src + (size_t)r * self->nfft;
        fftwf_complex *in_row = self->in_batch + (size_t)r * self->nfft;
        for (int k = 0; k < self->nfft; ++k) {
            in_row[k][0] = src_row[k][0] * self->win[k];
            in_row[k][1] = src_row[k][1] * self->win[k];
        }
    }

    fftwf_execute(self->plan);

    int half = self->nfft / 2;
    for (int r = 0; r < self->range_bins; ++r) {
        fftwf_complex *out_row = self->out_batch + (size_t)r * self->nfft;
        fftwf_complex *dst_row = doppler_map + (size_t)r * self->nfft;
        for (int k = 0; k < half; ++k) {
            dst_row[k][0]        = out_row[k + half][0];
            dst_row[k][1]        = out_row[k + half][1];
            dst_row[k + half][0] = out_row[k][0];
            dst_row[k + half][1] = out_row[k][1];
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = (double)sec + (double)nsec * 1e-9;
    return 0;
}

void fftw_serial_mtd_destroy(MTD *base, mtd_result_t *result);

static const MTDOps fftw_serial_ops = {
    .loop    = mtd_loop,
    .destroy = fftw_serial_mtd_destroy,
};

MTD* fftw_serial_mtd_create(const input_t *input, mtd_result_t *result)
{
    int ret;
    float lambda;
    FftwSerialMTD *self;

    if (!input || !result) { perror("input / result"); return NULL; }

    self = (FftwSerialMTD *)calloc(1, sizeof(*self));
    if (!self) { perror("fftw_serial_mtd malloc"); return NULL; }

    self->base.ops   = &fftw_serial_ops;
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

    size_t batch_sz = (size_t)self->range_bins * (size_t)self->nfft;
    self->in_batch  = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * batch_sz);
    self->out_batch = (fftwf_complex *)fftwf_malloc(sizeof(fftwf_complex) * batch_sz);
    if (!self->in_batch || !self->out_batch) { perror("in/out batch malloc"); return NULL; }

    self->plan = fftwf_plan_many_dft(1, &self->nfft, self->range_bins,
                                      self->in_batch,  NULL, 1, self->nfft,
                                      self->out_batch, NULL, 1, self->nfft,
                                      FFTW_FORWARD, FFTW_ESTIMATE);
    if (!self->plan) { perror("plan"); return NULL; }

    result->doppler_map = (void *)fftwf_malloc(
        sizeof(fftwf_complex) * (size_t)self->range_bins * (size_t)self->nfft);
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

void fftw_serial_mtd_destroy(MTD *base, mtd_result_t *result)
{
    FftwSerialMTD *self = (FftwSerialMTD *)base;

    if (self) {
        if (self->plan)      fftwf_destroy_plan(self->plan);
        if (self->in_batch)  fftwf_free(self->in_batch);
        if (self->out_batch) fftwf_free(self->out_batch);
        if (self->win)       free(self->win);
        free(self);
    }

    if (result) {
        if (result->doppler_map) { fftwf_free(result->doppler_map); result->doppler_map = NULL; }
        if (result->fd_axis)     { free(result->fd_axis);           result->fd_axis = NULL; }
        if (result->vel_axis)    { free(result->vel_axis);          result->vel_axis = NULL; }
        result->range_bins = 0;
        result->nfft = 0;
    }
}

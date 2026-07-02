#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <omp.h>

#include "fftw_mtd.h"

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

static int mtd_loop(MTD *base,
             const void *x,
             mtd_result_t *result,
             double *time)
{
    struct timespec start, end;
    long sec, nsec;
    FftwMTD *self = (FftwMTD *)base;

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

void fftw_mtd_destroy(MTD *base, mtd_result_t *result);

static const MTDOps fftw_ops = {
    .loop = mtd_loop,
    .destroy = fftw_mtd_destroy,
};

MTD* fftw_mtd_create(const input_t *input, mtd_result_t *result)
{
    int ret;
    float lambda;
    FftwMTD *self;
    
    if (!input || !result) {
        perror("input / result");
        return NULL;
    }

    self = (FftwMTD *)calloc(1, sizeof(*self));
    if (!self) {
        perror("fftw_mtd malloc");
        return NULL;
    }

    self->base.ops = &fftw_ops;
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
            FFTW_ESTIMATE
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

void fftw_mtd_destroy(MTD *base, mtd_result_t *result)
{
    FftwMTD *self = (FftwMTD *)(base);

    if (self) {
        if (self->thread_plan) {
            for (int t = 0; t < self->num_threads; ++t) {
                if (self->thread_plan[t]) {
                    fftwf_destroy_plan(self->thread_plan[t]);
                }
            }
            free(self->thread_plan);
        }

        if (self->thread_in) {
            for (int t = 0; t < self->num_threads; ++t) {
                if (self->thread_in[t]) {
                    fftwf_free(self->thread_in[t]);
                }
            }
            free(self->thread_in);
        }

        if (self->thread_out) {
            for (int t = 0; t < self->num_threads; ++t) {
                if (self->thread_out[t]) {
                    fftwf_free(self->thread_out[t]);
                }
            }
            free(self->thread_out);
        }

        if (self->win) {
            free(self->win);
        }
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

    free(self);
}


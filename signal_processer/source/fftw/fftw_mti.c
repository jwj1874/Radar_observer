#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <complex.h>
#include <fftw3.h>
#include <time.h>

#include "fftw_mti.h"

static int mti_loop(MTI *base, const void *x, void *y, double *time)
{
    struct timespec start, end;
    long sec, nsec;
    FftwMTI *self = (FftwMTI *)base;
    const fftwf_complex *cur, *prev, *pprev;
    fftwf_complex *out;

    clock_gettime(CLOCK_MONOTONIC, &start);

    if (!x || !y) {
        return -1;
    }

    if (self->range_bins <= 0 || self->num_pulses <= 0) {
        return -2;
    }

    if (self->order != 1 && self->order != 2) {
        return -3;
    }

    if (self->order == 1) {
        for (int r = 0; r < self->range_bins; r++) {
            for (int p = 1; p < self->num_pulses; p++) {
                cur  = &((fftwf_complex *)x)[r * self->num_pulses + p];
                prev = &((fftwf_complex *)x)[r * self->num_pulses + (p - 1)];
                out = &((fftwf_complex *)y)[r * self->num_pulses + p];

                *out = *cur - *prev;
            }
        }
    } else {
        for (int r = 0; r < self->range_bins; r++) {
            for (int p = 2; p < self->num_pulses; p++) {
                cur = &((fftwf_complex *)x)[r * self->num_pulses + p];
                prev = &((fftwf_complex *)x)[r * self->num_pulses + (p - 1)];
                pprev = &((fftwf_complex *)x)[r * self->num_pulses + (p - 2)];
                out = &((fftwf_complex *)y)[r * self->num_pulses + p];

                *out = *cur - 2.0f * *prev + *pprev;
            }
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = sec + nsec * 1e-9;
    return 0;
}

void fftw_mti_destroy(MTI *base, void **rxsig_mti);

static const MTIOps fftw_ops = {
    .loop = mti_loop,
    .destroy = fftw_mti_destroy,
};

MTI* fftw_mti_create(const input_t *input, int o, void **rxsig_mti)
{
    FftwMTI *self = (FftwMTI *)malloc(sizeof(*self));
    if (!self) {
        perror("fftw_mti malloc");
        return NULL;
    }

    self->base.ops = &fftw_ops;
    self->range_bins = input->cfg.num_fasttime_samples;
    self->num_pulses = input->cfg.num_pulses;
    self->order = o;

    *rxsig_mti = (void *)fftwf_malloc(sizeof(fftwf_complex) *
                                      (size_t)self->range_bins * (size_t)self->num_pulses);
    if (!*rxsig_mti) {
        perror("rxsig_mti malloc");
        free(self);
        return NULL;
    }

    return (MTI *)self;
}

void fftw_mti_destroy(MTI *base, void **rxsig_mti)
{
    if (rxsig_mti && *rxsig_mti) {
        fftwf_free(*rxsig_mti);
        *rxsig_mti = NULL;
    }

    free(base);
}

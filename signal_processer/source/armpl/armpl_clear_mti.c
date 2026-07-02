#include <string.h>
#include <armpl.h>
#include <complex.h>
#include <fftw3.h>
#include <time.h>
#include <stdlib.h>

#include "armpl_clear_mti.h"

static int mti_loop(MTI *base, const void *x, void *y, double *time)
{
    struct timespec start, end;
    long sec, nsec;
    clock_gettime(CLOCK_MONOTONIC, &start);

    ArmplClearMTI *self = (ArmplClearMTI *)base;
    int n, inc;

    if (!x || !y) {
        return -1;
    }

    if (self->range_bins <= 0 || self->num_pulses <= 0) {
        return -2;
    }

    if (self->order != 1 && self->order != 2) {
        return -3;
    }

    memset(y, 0, sizeof(fftwf_complex) * (size_t)self->range_bins * (size_t)self->num_pulses);

    if (self->order == 1) {
        fftwf_complex alpha = -1.0f + 0.0f * I;
        n = self->num_pulses - 1;
        inc = 1;
        #pragma omp simd
        for (int r = 0; r < self->range_bins; r++) {
            ccopy_(&n, &((fftwf_complex *)x)[r * self->num_pulses + 1], &inc, &((fftwf_complex *)y)[r * self->num_pulses + 1], &inc);
            caxpy_(&n, &alpha, &((fftwf_complex *)x)[r * self->num_pulses], &inc, &((fftwf_complex *)y)[r * self->num_pulses + 1], &inc);
        }
    } else {
        fftwf_complex alpha_m2 = -2.0f + 0.0f * I;
        fftwf_complex alpha_p1 =  1.0f + 0.0f * I;
        n = self->num_pulses - 2;
        inc = 1;
        #pragma omp simd
        for (int r = 0; r < self->range_bins; r++) {
            ccopy_(&n, &((fftwf_complex *)x)[r * self->num_pulses + 2], &inc, &((fftwf_complex *)y)[r * self->num_pulses + 2], &inc);
            caxpy_(&n, &alpha_m2, &((fftwf_complex *)x)[r * self->num_pulses + 1], &inc,
                   &((fftwf_complex *)y)[r * self->num_pulses + 2], &inc);
            caxpy_(&n, &alpha_p1, &((fftwf_complex *)x)[r * self->num_pulses], &inc,
                   &((fftwf_complex *)y)[r * self->num_pulses + 2], &inc);
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = sec + nsec * 1e-9;
    return 0;
}

void armpl_clear_mti_destroy(MTI *base, void **rxsig_mti);

static const MTIOps armpl_clear_ops = {
    .loop = mti_loop,
    .destroy = armpl_clear_mti_destroy,
};

MTI* armpl_clear_mti_create(const input_t *input, int o, void **rxsig_mti)
{
    ArmplClearMTI *self;

    self = (ArmplClearMTI *)malloc(sizeof(*self));
    if (!self) {
        perror("armpl_clear_mti malloc");
        return NULL;
    }

    self->base.ops = &armpl_clear_ops;
    self->range_bins = input->cfg.num_fasttime_samples;
    self->num_pulses = input->cfg.num_pulses;
    self->order = o;

    *rxsig_mti = (void *)fftwf_malloc(sizeof(fftwf_complex) *
                                      (size_t)self->range_bins * (size_t)self->num_pulses);
    memset(*rxsig_mti, 0, sizeof(fftwf_complex) *
                    (size_t)self->range_bins *
                    (size_t)self->num_pulses);
    if (!*rxsig_mti) {
        perror("rxsig_mti malloc");
        return NULL;
    }

    return (MTI *)(self);
}

void armpl_clear_mti_destroy(MTI *base, void **rxsig_mti)
{
    ArmplClearMTI *self = (ArmplClearMTI *)(base);

    if (*rxsig_mti) {
        fftwf_free(*rxsig_mti);
    }

    if (self) {
        free(self);
    }
}

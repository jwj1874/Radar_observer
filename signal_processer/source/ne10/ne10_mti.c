#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <NE10.h>
#include <time.h>

#include "ne10_mti.h"

static int mti_loop(MTI *base, const void *x, void *y, double *time)
{
    struct timespec start, end;
    long sec, nsec;
    Ne10MTI *self = (Ne10MTI *)base;
    const ne10_fft_cpx_float32_t *cur, *prev, *pprev;
    ne10_fft_cpx_float32_t *out;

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
                cur  = &((ne10_fft_cpx_float32_t *)x)[r * self->num_pulses + p];
                prev = &((ne10_fft_cpx_float32_t *)x)[r * self->num_pulses + (p - 1)];
                out = &((ne10_fft_cpx_float32_t *)y)[r * self->num_pulses + p];

                out->r = cur->r - prev->r;
                out->i = cur->i - prev->i;
            }
        }
    } else {
        for (int r = 0; r < self->range_bins; r++) {
            for (int p = 2; p < self->num_pulses; p++) {
                cur = &((ne10_fft_cpx_float32_t *)x)[r * self->num_pulses + p];
                prev = &((ne10_fft_cpx_float32_t *)x)[r * self->num_pulses + (p - 1)];
                pprev = &((ne10_fft_cpx_float32_t *)x)[r * self->num_pulses + (p - 2)];
                out = &((ne10_fft_cpx_float32_t *)y)[r * self->num_pulses + p];

                out->r = cur->r - 2.0f * prev->r + pprev->r;
                out->i = cur->i - 2.0f * prev->i + pprev->i;
            }
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = sec + nsec * 1e-9;
    return 0;
}

void ne10_mti_destroy(MTI *base, void **rxsig_mti);

static const MTIOps ne10_ops = {
    .loop = mti_loop,
    .destroy = ne10_mti_destroy,
};

MTI* ne10_mti_create(const input_t *input, int o, void **rxsig_mti)
{
    Ne10MTI *self = (Ne10MTI *)malloc(sizeof(*self));
    if (!self) {
        perror("ne10_mti malloc");
        return NULL;
    }

    self->base.ops = &ne10_ops;
    self->range_bins = input->cfg.num_fasttime_samples;
    self->num_pulses = input->cfg.num_pulses;
    self->order = o;

    *rxsig_mti = (void *)malloc(sizeof(ne10_fft_cpx_float32_t) *
                                (size_t)self->range_bins * (size_t)self->num_pulses);
    if (!*rxsig_mti) {
        perror("rxsig_mti malloc");
        free(self);
        return NULL;
    }

    return (MTI *)self;
}

void ne10_mti_destroy(MTI *base, void **rxsig_mti)
{
    if (rxsig_mti && *rxsig_mti) {
        free(*rxsig_mti);
        *rxsig_mti = NULL;
    }

    free(base);
}

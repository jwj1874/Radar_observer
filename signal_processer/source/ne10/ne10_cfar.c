#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <NE10.h>
#include <time.h>

#include "ne10_cfar.h"

static int cfar_loop(CFAR *base,
              const mtd_result_t *result,
              float *power_map,
              int   *det_mask,
              float *threshold_map,
              double *time)
{
    struct timespec start, end;
    long sec, nsec;
    Ne10CFAR *self = (Ne10CFAR *)base;
    ne10_fft_cpx_float32_t v;
    int win_r, win_d;
    int outer_cells, guard_cells, training_count;
    float inv_training_count, final_scale;
    float noise_outer, noise_guard, noise_sum;
    int idx;

    clock_gettime(CLOCK_MONOTONIC, &start);

    if (!power_map || !det_mask || !threshold_map || !result || !result->doppler_map || !time) {
        return -1;
    }
    if (self->num_range_bins <= 0 || self->num_doppler_bins <= 0) {
        return -2;
    }
    if (self->num_train_r < 0 || self->num_train_d < 0 ||
        self->num_guard_r < 0 || self->num_guard_d < 0 ||
        self->scale <= 0.0f) {
        return -3;
    }

    for (int r = 0; r < self->num_range_bins; ++r) {
        for (int d = 0; d < self->num_doppler_bins; ++d) {
            v = ((ne10_fft_cpx_float32_t *)result->doppler_map)[r * self->num_doppler_bins + d];
            power_map[r * self->num_doppler_bins + d] = v.r * v.r + v.i * v.i;
        }
    }

    win_r = self->num_train_r + self->num_guard_r;
    win_d = self->num_train_d + self->num_guard_d;
    if (self->num_range_bins <= 2 * win_r || self->num_doppler_bins <= 2 * win_d) {
        return -4;
    }

    outer_cells = (2 * win_r + 1) * (2 * win_d + 1);
    guard_cells = (2 * self->num_guard_r + 1) * (2 * self->num_guard_d + 1);
    training_count = outer_cells - guard_cells;
    if (training_count <= 0) {
        return -5;
    }

    inv_training_count = 1.0f / (float)training_count;
    final_scale = self->scale * inv_training_count;

    int or1 = 0;
    int or2 = 2 * win_r;
    int gr1 = win_r - self->num_guard_r;
    int gr2 = win_r + self->num_guard_r;

    for (int d = 0; d < self->num_doppler_bins; ++d) {
        float sum_o = 0.0f;
        float sum_g = 0.0f;

        for (int rr = or1; rr <= or2; ++rr) {
            sum_o += power_map[rr * self->num_doppler_bins + d];
        }
        for (int rr = gr1; rr <= gr2; ++rr) {
            sum_g += power_map[rr * self->num_doppler_bins + d];
        }

        self->col_sum_outer[d] = sum_o;
        self->col_sum_guard[d] = sum_g;
    }

    for (int r = win_r; r < self->num_range_bins - win_r; ++r) {
        if (r > win_r) {
            or1 = r - win_r;
            or2 = r + win_r;
            gr1 = r - self->num_guard_r;
            gr2 = r + self->num_guard_r;

            for (int d = 0; d < self->num_doppler_bins; ++d) {
                self->col_sum_outer[d] += power_map[or2 * self->num_doppler_bins + d]
                                        - power_map[(or1 - 1) * self->num_doppler_bins + d];
                self->col_sum_guard[d] += power_map[gr2 * self->num_doppler_bins + d]
                                        - power_map[(gr1 - 1) * self->num_doppler_bins + d];
            }
        }

        noise_outer = 0.0f;
        noise_guard = 0.0f;
        for (int d = 0; d <= 2 * win_d; ++d) {
            noise_outer += self->col_sum_outer[d];
        }
        for (int d = win_d - self->num_guard_d; d <= win_d + self->num_guard_d; ++d) {
            noise_guard += self->col_sum_guard[d];
        }

        for (int d = win_d; d < self->num_doppler_bins - win_d; ++d) {
            noise_sum = noise_outer - noise_guard;
            idx = r * self->num_doppler_bins + d;

            threshold_map[idx] = fmaxf(0.0f, final_scale * noise_sum);
            det_mask[idx] = (power_map[idx] > threshold_map[idx]) ? 1 : 0;

            noise_outer += self->col_sum_outer[d + win_d + 1]
                         - self->col_sum_outer[d - win_d];
            noise_guard += self->col_sum_guard[d + self->num_guard_d + 1]
                         - self->col_sum_guard[d - self->num_guard_d];
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec  = end.tv_sec  - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = (double)sec + (double)nsec * 1e-9;
    return 0;
}

void ne10_cfar_destroy(CFAR *base, float **power_map, float **threshold_map, int **det_mask);

static const CFAROps ne10_ops = {
    .loop = cfar_loop,
    .destroy = ne10_cfar_destroy,
};

CFAR* ne10_cfar_create(const input_t *input, int tr, int td, int gr, int gd, float pfa,
                       float **power_map, float **threshold_map, int **det_mask)
{
    int win_r, win_d;
    int outer_cells, guard_cells, training_count;
    Ne10CFAR *self;

    if (!input || !power_map || !threshold_map || !det_mask) {
        perror("input / output");
        return NULL;
    }
    if (pfa <= 0.0f || pfa >= 1.0f) {
        perror("pfa");
        return NULL;
    }

    self = (Ne10CFAR *)calloc(1, sizeof(*self));
    if (!self) {
        perror("ne10_cfar malloc");
        return NULL;
    }

    self->base.ops = &ne10_ops;
    self->num_range_bins = input->cfg.num_fasttime_samples;
    self->num_doppler_bins = input->cfg.num_pulses;
    self->num_train_r = tr;
    self->num_train_d = td;
    self->num_guard_r = gr;
    self->num_guard_d = gd;

    win_r = self->num_train_r + self->num_guard_r;
    win_d = self->num_train_d + self->num_guard_d;
    outer_cells = (2 * win_r + 1) * (2 * win_d + 1);
    guard_cells = (2 * self->num_guard_r + 1) * (2 * self->num_guard_d + 1);
    training_count = outer_cells - guard_cells;
    if (training_count <= 0) {
        perror("training count");
        free(self);
        return NULL;
    }

    self->scale = (float)training_count *
            (powf(pfa, -1.0f / (float)training_count) - 1.0f);
    self->col_sum_outer = (float *)malloc(sizeof(float) * (size_t)self->num_doppler_bins);
    self->col_sum_guard = (float *)malloc(sizeof(float) * (size_t)self->num_doppler_bins);
    if (!self->col_sum_outer || !self->col_sum_guard) {
        perror("col_sum_outer / col_sum_guard");
        return NULL;
    }

    *power_map = (float *)malloc(sizeof(float) * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    *threshold_map = (float *)malloc(sizeof(float) * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    *det_mask = (int *)malloc(sizeof(int) * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    if (!*power_map || !*threshold_map || !*det_mask) {
        perror("power_map / threshold_map / det_mask");
        return NULL;
    }

    return (CFAR *)self;
}

void ne10_cfar_destroy(CFAR *base, float **power_map, float **threshold_map, int **det_mask)
{
    Ne10CFAR *self = (Ne10CFAR *)base;

    if (self) {
        free(self->col_sum_outer);
        free(self->col_sum_guard);
    }
    if (det_mask && *det_mask) {
        free(*det_mask);
        *det_mask = NULL;
    }
    if (threshold_map && *threshold_map) {
        free(*threshold_map);
        *threshold_map = NULL;
    }
    if (power_map && *power_map) {
        free(*power_map);
        *power_map = NULL;
    }

    free(self);
}

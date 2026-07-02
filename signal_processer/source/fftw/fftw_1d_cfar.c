#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <complex.h>
#include <fftw3.h>
#include <time.h>

#include "fftw_1d_cfar.h"

static int fftw_1d_cfar_loop(CFAR *base,
                              const mtd_result_t *result,
                              float *power_map,
                              int   *det_mask,
                              float *threshold_map,
                              double *time)
{
    struct timespec start, end;
    long sec, nsec;
    clock_gettime(CLOCK_MONOTONIC, &start);

    Fftw1DCFAR *self = (Fftw1DCFAR *)base;
    fftwf_complex v;
    int win_r;
    int outer_cells, guard_cells, training_count;
    float inv_training_count, final_scale;
    float sum;
    int idx;

    if (!power_map || !det_mask || !threshold_map || !result || !result->doppler_map) {
        return -1;
    }
    if (self->num_range_bins <= 0 || self->num_doppler_bins <= 0) {
        return -2;
    }
    if (self->num_train_r < 0 || self->num_guard_r < 0 || self->scale <= 0.0f) {
        return -3;
    }

    for (int r = 0; r < self->num_range_bins; ++r) {
        for (int d = 0; d < self->num_doppler_bins; ++d) {
            v = ((fftwf_complex *)result->doppler_map)[r * self->num_doppler_bins + d];
            power_map[r * self->num_doppler_bins + d] = crealf(v * conjf(v));
        }
    }

    win_r = self->num_train_r + self->num_guard_r;
    if (self->num_range_bins <= 2 * win_r) {
        return -4;
    }

    memset(det_mask, 0, (size_t)(self->num_range_bins * self->num_doppler_bins) * sizeof(int));
    memset(threshold_map, 0, (size_t)(self->num_range_bins * self->num_doppler_bins) * sizeof(float));

    outer_cells = (2 * win_r + 1);
    guard_cells = (2 * self->num_guard_r + 1);
    training_count = outer_cells - guard_cells;
    if (training_count <= 0) {
        return -5;
    }

    inv_training_count = 1.0f / (float)training_count;
    final_scale = self->scale * inv_training_count;

    memset(self->col_sum_outer, 0, sizeof(float) * self->num_doppler_bins);
    memset(self->col_sum_guard, 0, sizeof(float) * self->num_doppler_bins);

    for (int rr = 0; rr <= 2 * win_r; ++rr) {
        int row = rr * self->num_doppler_bins;
        for (int d = 0; d < self->num_doppler_bins; ++d) {
            self->col_sum_outer[d] += power_map[row + d];
        }
    }

    for (int rr = win_r - self->num_guard_r; rr <= win_r + self->num_guard_r; ++rr) {
        int row = rr * self->num_doppler_bins;
        for (int d = 0; d < self->num_doppler_bins; ++d) {
            self->col_sum_guard[d] += power_map[row + d];
        }
    }

    for (int r = win_r; r < self->num_range_bins - win_r; ++r) {
        int base_idx = r * self->num_doppler_bins;

        for (int d = 0; d < self->num_doppler_bins; ++d) {
            idx = base_idx + d;

            sum = self->col_sum_outer[d] - self->col_sum_guard[d];

            threshold_map[idx] = fmaxf(0.0f, final_scale * sum);
            det_mask[idx] = (power_map[idx] > threshold_map[idx]) ? 1 : 0;
        }

        if (r + 1 < self->num_range_bins - win_r) {
            int old_outer = (r - win_r) * self->num_doppler_bins;
            int new_outer = (r + win_r + 1) * self->num_doppler_bins;
            int old_guard = (r - self->num_guard_r) * self->num_doppler_bins;
            int new_guard = (r + self->num_guard_r + 1) * self->num_doppler_bins;

            for (int d = 0; d < self->num_doppler_bins; ++d) {
                self->col_sum_outer[d] -= power_map[old_outer + d];
                self->col_sum_outer[d] += power_map[new_outer + d];

                self->col_sum_guard[d] -= power_map[old_guard + d];
                self->col_sum_guard[d] += power_map[new_guard + d];
            }
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec  = end.tv_sec  - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = (double)sec + nsec * 1e-9;
    return 0;
}

void fftw_1d_cfar_destroy(CFAR *base, float **power_map, float **threshold_map, int **det_mask);

static const CFAROps fftw_1d_ops = {
    .loop    = fftw_1d_cfar_loop,
    .destroy = fftw_1d_cfar_destroy,
};

CFAR* fftw_1d_cfar_create(const input_t *input, int tr, int gr, float pfa,
                           float **power_map, float **threshold_map, int **det_mask)
{
    int win_r;
    int outer_cells, guard_cells, training_count;
    Fftw1DCFAR *self;

    if (pfa <= 0.0f || pfa >= 1.0f) {
        perror("pfa");
        return NULL;
    }

    self = (Fftw1DCFAR *)malloc(sizeof(*self));
    if (!self) {
        perror("fftw_1d_cfar malloc");
        return NULL;
    }

    self->base.ops = &fftw_1d_ops;
    self->num_range_bins = input->cfg.num_fasttime_samples;
    self->num_doppler_bins = input->cfg.num_pulses;
    self->num_train_r = tr;
    self->num_guard_r = gr;
    win_r = self->num_train_r + self->num_guard_r;
    outer_cells = (2 * win_r + 1);
    guard_cells = (2 * self->num_guard_r + 1);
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
        free(self);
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

void fftw_1d_cfar_destroy(CFAR *base, float **power_map, float **threshold_map, int **det_mask)
{
    Fftw1DCFAR *self = (Fftw1DCFAR *)base;

    if (self->col_sum_outer) { free(self->col_sum_outer); self->col_sum_outer = NULL; }
    if (self->col_sum_guard) { free(self->col_sum_guard); self->col_sum_guard = NULL; }
    if (*det_mask) { free(*det_mask); *det_mask = NULL; }
    if (*threshold_map) { free(*threshold_map); *threshold_map = NULL; }
    if (*power_map) { free(*power_map); *power_map = NULL; }
    if (self) { free(self); }
}

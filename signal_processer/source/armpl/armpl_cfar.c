#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <complex.h>
#include <fftw3.h>
#include <time.h>

#include "armpl_cfar.h"

static int cfar_loop(CFAR *base,
              const mtd_result_t *result,
              float *power_map,
              int   *det_mask,
              float *threshold_map,
              double *time)
{
    struct timespec start, end;
    long sec, nsec;
    clock_gettime(CLOCK_MONOTONIC, &start);

    ArmplCFAR *self = (ArmplCFAR *)base;
    fftwf_complex v;
    int win_r, win_d;
    int outer_cells, guard_cells, training_count;
    float inv_training_count, final_scale;
    float noise_outer, noise_guard, noise_sum;
    int idx;

    if (!power_map || !det_mask || !threshold_map || !result || !result->doppler_map) {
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
            v = ((fftwf_complex *)result->doppler_map)[r * self->num_doppler_bins + d];
            power_map[r * self->num_doppler_bins + d] = crealf(v * conjf(v));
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

    /* Initialize column sums at the first r(win_r) position. */
    int or1 = win_r - win_r,       or2 = win_r + win_r;       /* 0 ~ 2*win_r */
    int gr1 = win_r - self->num_guard_r, gr2 = win_r + self->num_guard_r;

    for (int d = 0; d < self->num_doppler_bins; ++d) {
        float sum_o = 0.0f, sum_g = 0.0f;
        for (int rr = or1; rr <= or2; ++rr)
            sum_o += power_map[rr * self->num_doppler_bins + d];
        for (int rr = gr1; rr <= gr2; ++rr)
            sum_g += power_map[rr * self->num_doppler_bins + d];
        self->col_sum_outer[d] = sum_o;
        self->col_sum_guard[d] = sum_g;
    }

    /* CFAR detection loop. */
    for (int r = win_r; r < self->num_range_bins - win_r; ++r) {

        /* Update column sums by sliding along range after the first r.
         * The first r was initialized above. */
        if (r > win_r) {
            or1 = r - win_r; or2 = r + win_r;
            gr1 = r - self->num_guard_r; gr2 = r + self->num_guard_r;
            for (int d = 0; d < self->num_doppler_bins; ++d) {
                self->col_sum_outer[d] += power_map[or2 * self->num_doppler_bins + d]
                                  - power_map[(or1 - 1) * self->num_doppler_bins + d];
                self->col_sum_guard[d] += power_map[gr2 * self->num_doppler_bins + d]
                                  - power_map[(gr1 - 1) * self->num_doppler_bins + d];
            }
        }

        /* Initialize the noise sum at the first d(win_d) position. */
        noise_outer = 0.0f;
        noise_guard = 0.0f;
        for (int d = 0; d <= 2 * win_d; ++d)
            noise_outer += self->col_sum_outer[d];
        for (int d = win_d - self->num_guard_d; d <= win_d + self->num_guard_d; ++d)
            noise_guard += self->col_sum_guard[d];

        /* Slide along Doppler bins. */
        for (int d = win_d; d < self->num_doppler_bins - win_d; ++d) {

            noise_sum = noise_outer - noise_guard;
            idx = r * self->num_doppler_bins + d;

            threshold_map[idx] = fmaxf(0.0f, final_scale * noise_sum);
            det_mask[idx] = (power_map[idx] > threshold_map[idx]) ? 1 : 0;

            /* Update sliding sums for the next d. */
            noise_outer += self->col_sum_outer[d + win_d + 1]
                         - self->col_sum_outer[d - win_d];
            noise_guard += self->col_sum_guard[d + self->num_guard_d + 1]
                         - self->col_sum_guard[d - self->num_guard_d];
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec  = end.tv_sec  - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = (double)sec + nsec * 1e-9;
    return 0;
}

void armpl_cfar_destroy(CFAR *base, float **power_map, float **threshold_map, int **det_mask);

static const CFAROps armpl_ops = {
    .loop = cfar_loop,
    .destroy = armpl_cfar_destroy,
};

CFAR* armpl_cfar_create(const input_t *input, int tr, int td, int gr, int gd, float pfa, float **power_map, float **threshold_map, int **det_mask)
{
    int win_r, win_d;
    int outer_cells, guard_cells, training_count;
    ArmplCFAR *self;
    
    if (pfa <= 0.0f || pfa >= 1.0f) {
        perror("pfa");
        return NULL;
    }

    self = (ArmplCFAR *)malloc(sizeof(*self));
    if (!self) {
        perror("armpl_cfar malloc");
        return NULL;
    }

    self->base.ops = &armpl_ops;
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

    return (CFAR *)(self);
}


void armpl_cfar_destroy(CFAR *base, float **power_map, float **threshold_map, int **det_mask)
{
    ArmplCFAR *self = (ArmplCFAR *)(base);

    if (self->col_sum_outer) { free(self->col_sum_outer); self->col_sum_outer = NULL; }
    if (self->col_sum_guard) { free(self->col_sum_guard); self->col_sum_guard = NULL; }
    if (*det_mask) { free(*det_mask); *det_mask = NULL; }
    if (*threshold_map){ free(*threshold_map);*threshold_map= NULL; }
    if (*power_map) { free(*power_map); *power_map = NULL; }
    if (self) { free(self); }
}

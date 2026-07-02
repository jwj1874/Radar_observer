#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>
#include <fftw3.h>
#include <time.h>

#include "armpl_naive_cfar.h"

static int cfar_loop(CFAR *base,
                     const mtd_result_t *result,
                     float *power_map,
                     int *det_mask,
                     float *threshold_map,
                     double *time)
{
    struct timespec start, end;
    long sec, nsec;
    clock_gettime(CLOCK_MONOTONIC, &start);

    ArmplNaiveCFAR *self = (ArmplNaiveCFAR *)base;

    if (!power_map || !det_mask || !threshold_map || !result || !result->doppler_map)
        return -1;
    if (self->num_range_bins <= 0 || self->num_doppler_bins <= 0)
        return -2;

    int nr = self->num_range_bins;
    int nd = self->num_doppler_bins;
    int win_r = self->num_train_r + self->num_guard_r;
    int win_d = self->num_train_d + self->num_guard_d;

    for (int r = 0; r < nr; ++r) {
        for (int d = 0; d < nd; ++d) {
            fftwf_complex v = ((fftwf_complex *)result->doppler_map)[r * nd + d];
            power_map[r * nd + d] = crealf(v * conjf(v));
        }
    }

    memset(det_mask, 0, (size_t)nr * (size_t)nd * sizeof(int));
    memset(threshold_map, 0, (size_t)(self->num_range_bins * self->num_doppler_bins) * sizeof(float));

    for (int r = win_r; r < nr - win_r; ++r) {
        for (int d = win_d; d < nd - win_d; ++d) {
            float outer = 0.0f, guard = 0.0f;

            for (int dr = -win_r; dr <= win_r; ++dr) {
                for (int dd = -win_d; dd <= win_d; ++dd) {
                    float v = power_map[(r + dr) * nd + (d + dd)];
                    outer += v;
                    if (dr >= -self->num_guard_r && dr <= self->num_guard_r &&
                        dd >= -self->num_guard_d && dd <= self->num_guard_d)
                        guard += v;
                }
            }

            int idx = r * nd + d;
            threshold_map[idx] = fmaxf(0.0f, self->final_scale * (outer - guard));
            det_mask[idx] = (power_map[idx] > threshold_map[idx]) ? 1 : 0;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec  = end.tv_sec  - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = (double)sec + nsec * 1e-9;
    return 0;
}

void armpl_naive_cfar_destroy(CFAR *base, float **power_map,
                              float **threshold_map, int **det_mask);

static const CFAROps armpl_naive_ops = {
    .loop    = cfar_loop,
    .destroy = armpl_naive_cfar_destroy,
};

CFAR* armpl_naive_cfar_create(const input_t *input,
                              int tr, int td, int gr, int gd, float pfa,
                              float **power_map,
                              float **threshold_map,
                              int **det_mask)
{
    ArmplNaiveCFAR *self;
    int win_r, win_d, outer_cells, guard_cells, training_count;

    if (pfa <= 0.0f || pfa >= 1.0f) { perror("pfa"); return NULL; }

    self = (ArmplNaiveCFAR *)malloc(sizeof(*self));
    if (!self) { perror("armpl_naive_cfar malloc"); return NULL; }

    self->base.ops       = &armpl_naive_ops;
    self->num_range_bins  = input->cfg.num_fasttime_samples;
    self->num_doppler_bins = input->cfg.num_pulses;
    self->num_train_r    = tr;
    self->num_train_d    = td;
    self->num_guard_r    = gr;
    self->num_guard_d    = gd;

    win_r = tr + gr;
    win_d = td + gd;
    outer_cells    = (2 * win_r + 1) * (2 * win_d + 1);
    guard_cells    = (2 * gr + 1)    * (2 * gd + 1);
    training_count = outer_cells - guard_cells;
    if (training_count <= 0) { perror("training count"); return NULL; }

    self->final_scale = powf(pfa, -1.0f / (float)training_count) - 1.0f;

    *power_map     = (float *)malloc(sizeof(float) * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    *threshold_map = (float *)malloc(sizeof(float) * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    *det_mask      = (int   *)malloc(sizeof(int)   * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    if (!*power_map || !*threshold_map || !*det_mask) {
        perror("power_map / threshold_map / det_mask"); return NULL;
    }

    return (CFAR *)self;
}

void armpl_naive_cfar_destroy(CFAR *base, float **power_map,
                              float **threshold_map, int **det_mask)
{
    ArmplNaiveCFAR *self = (ArmplNaiveCFAR *)base;

    if (*det_mask)      { free(*det_mask);      *det_mask      = NULL; }
    if (*threshold_map) { free(*threshold_map); *threshold_map = NULL; }
    if (*power_map)     { free(*power_map);     *power_map     = NULL; }
    if (self)           { free(self); }
}

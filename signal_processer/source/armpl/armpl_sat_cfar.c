#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>
#include <fftw3.h>
#include <omp.h>
#include <time.h>

#include "armpl_sat_cfar.h"

static inline float sat_query(const float *sat, int nd,
                              int r1, int d1, int r2, int d2)
{
    float s = sat[r2 * nd + d2];
    if (r1 > 0) s -= sat[(r1 - 1) * nd + d2];
    if (d1 > 0) s -= sat[r2 * nd + (d1 - 1)];
    if (r1 > 0 && d1 > 0) s += sat[(r1 - 1) * nd + (d1 - 1)];
    return s;
}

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

    ArmplSatCFAR *self = (ArmplSatCFAR *)base;

    if (!power_map || !det_mask || !threshold_map || !result || !result->doppler_map)
        return -1;
    if (self->num_range_bins <= 0 || self->num_doppler_bins <= 0)
        return -2;

    int nr   = self->num_range_bins;
    int nd   = self->num_doppler_bins;
    int win_r = self->num_train_r + self->num_guard_r;
    int win_d = self->num_train_d + self->num_guard_d;
    int gr   = self->num_guard_r;
    int gd   = self->num_guard_d;

    /* Power map */
    #pragma omp parallel for schedule(static)
    for (int r = 0; r < nr; ++r) {
        for (int d = 0; d < nd; ++d) {
            fftwf_complex v =
                ((fftwf_complex *)result->doppler_map)[r * nd + d];
            power_map[r * nd + d] = crealf(v * conjf(v));
        }
    }

    /* SAT step 1: row-wise prefix sum (each row is independent) */
    #pragma omp parallel for schedule(static)
    for (int r = 0; r < nr; ++r) {
        self->sat[r * nd + 0] = power_map[r * nd + 0];
        for (int d = 1; d < nd; ++d)
            self->sat[r * nd + d] = self->sat[r * nd + d - 1] + power_map[r * nd + d];
    }

    /* SAT step 2: column-wise prefix sum (each column is independent) */
    #pragma omp parallel for schedule(static)
    for (int d = 0; d < nd; ++d) {
        for (int r = 1; r < nr; ++r)
            self->sat[r * nd + d] += self->sat[(r - 1) * nd + d];
    }

    /* Detection: O(1) per cell via SAT query */
    #pragma omp parallel for schedule(static)
    for (int r = win_r; r < nr - win_r; ++r) {
        for (int d = win_d; d < nd - win_d; ++d) {
            float outer = sat_query(self->sat, nd,
                                    r - win_r, d - win_d,
                                    r + win_r, d + win_d);
            float guard = sat_query(self->sat, nd,
                                    r - gr, d - gd,
                                    r + gr, d + gd);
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

void armpl_sat_cfar_destroy(CFAR *base, float **power_map,
                            float **threshold_map, int **det_mask);

static const CFAROps armpl_sat_ops = {
    .loop    = cfar_loop,
    .destroy = armpl_sat_cfar_destroy,
};

CFAR* armpl_sat_cfar_create(const input_t *input,
                            int tr, int td, int gr, int gd, float pfa,
                            float **power_map,
                            float **threshold_map,
                            int **det_mask)
{
    ArmplSatCFAR *self;
    int win_r, win_d, outer_cells, guard_cells, training_count;

    if (pfa <= 0.0f || pfa >= 1.0f) { perror("pfa"); return NULL; }

    self = (ArmplSatCFAR *)malloc(sizeof(*self));
    if (!self) { perror("armpl_sat_cfar malloc"); return NULL; }

    self->base.ops        = &armpl_sat_ops;
    self->num_range_bins  = input->cfg.num_fasttime_samples;
    self->num_doppler_bins = input->cfg.num_pulses;
    self->num_train_r     = tr;
    self->num_train_d     = td;
    self->num_guard_r     = gr;
    self->num_guard_d     = gd;

    win_r = tr + gr;
    win_d = td + gd;
    outer_cells    = (2 * win_r + 1) * (2 * win_d + 1);
    guard_cells    = (2 * gr + 1)    * (2 * gd + 1);
    training_count = outer_cells - guard_cells;
    if (training_count <= 0) { perror("training count"); return NULL; }

    self->final_scale = powf(pfa, -1.0f / (float)training_count) - 1.0f;

    self->sat = (float *)malloc(
        sizeof(float) * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    if (!self->sat) { perror("sat malloc"); return NULL; }

    *power_map     = (float *)malloc(sizeof(float) * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    *threshold_map = (float *)malloc(sizeof(float) * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    *det_mask      = (int   *)malloc(sizeof(int)   * (size_t)self->num_range_bins * (size_t)self->num_doppler_bins);
    if (!*power_map || !*threshold_map || !*det_mask) {
        perror("power_map / threshold_map / det_mask"); return NULL;
    }

    return (CFAR *)self;
}

void armpl_sat_cfar_destroy(CFAR *base, float **power_map,
                            float **threshold_map, int **det_mask)
{
    ArmplSatCFAR *self = (ArmplSatCFAR *)base;

    if (*det_mask)      { free(*det_mask);      *det_mask      = NULL; }
    if (*threshold_map) { free(*threshold_map); *threshold_map = NULL; }
    if (*power_map)     { free(*power_map);     *power_map     = NULL; }
    if (self) {
        if (self->sat) free(self->sat);
        free(self);
    }
}

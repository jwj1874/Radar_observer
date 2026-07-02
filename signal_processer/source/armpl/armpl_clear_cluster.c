#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <complex.h>
#include <fftw3.h>
#include <time.h>

#include "armpl_clear_cluster.h"

static float get_range_from_bin(int r_idx, float fs, float c)
{
    return ((float)r_idx) * c / (2.0f * fs);
}

static float get_velocity_from_bin(int d_idx, const mtd_result_t *result)
{
    return result->vel_axis[d_idx];
}

static int compare_cluster_peak_desc(const void *a, const void *b)
{
    const ArmplClearClusterPeak *pa = (const ArmplClearClusterPeak *)a;
    const ArmplClearClusterPeak *pb = (const ArmplClearClusterPeak *)b;

    if (pa->peak_power < pb->peak_power) return 1;
    if (pa->peak_power > pb->peak_power) return -1;
    return 0;
}

static int cluster_loop(
    Cluster *base,
    const int *det_mask,
    const float *power_map,
    sig_processing_data_t *out,
    int max_targets,
    const mtd_result_t *result,
    double *time
)
{
    struct timespec start, end;
    long sec, nsec;
    clock_gettime(CLOCK_MONOTONIC, &start);

    ArmplClearCluster *self = (ArmplClearCluster *)base;
    int cluster_count, found, idx, cur_idx;
    int front, rear, peak_r, peak_d;
    float peak_power, cur_power;
    ArmplClearClusterNode cur;
    int nr, nd, nidx;

    if (!det_mask || !power_map || !out || !result) {
        return -1;
    }
    if (self->num_range_bins <= 0 || self->num_doppler_bins <= 0 || max_targets <= 0) {
        return 0;
    }

    memset(out, 0, sizeof(sig_processing_data_t) * MAX_TARGET_NUM);
    memset(self->queue, 0, (size_t)self->total * sizeof(ArmplClearClusterNode));
    memset(self->clusters, 0, (size_t)self->total * sizeof(ArmplClearClusterPeak));

    memset(self->visited, 0, (size_t)self->total * sizeof(uint8_t));

    cluster_count = 0;
    for (int r = 0; r < self->num_range_bins; ++r) {
        for (int d = 0; d < self->num_doppler_bins; ++d) {
            idx = r * self->num_doppler_bins + d;
            if (!det_mask[idx] || self->visited[idx]) {
                continue;
            }

            front = 0;
            rear = 0;
            peak_r = r;
            peak_d = d;
            peak_power = power_map[idx];

            self->visited[idx] = 1;
            self->queue[rear++] = (ArmplClearClusterNode){ r, d };
            while (front < rear) {
                cur = self->queue[front++];
                cur_idx = cur.r * self->num_doppler_bins + cur.d;
                cur_power = power_map[cur_idx];

                if (cur_power > peak_power) {
                    peak_power = cur_power;
                    peak_r = cur.r;
                    peak_d = cur.d;
                }

                for (int dr = -self->range_radius; dr <= self->range_radius; ++dr) {
                    for (int dd = -self->doppler_radius; dd <= self->doppler_radius; ++dd) {
                        if (dr == 0 && dd == 0) {
                            continue;
                        }

                        nr = cur.r + dr;
                        nd = cur.d + dd;
                        if (nr < 0 || nr >= self->num_range_bins ||
                            nd < 0 || nd >= self->num_doppler_bins) {
                            continue;
                        }

                        nidx = nr * self->num_doppler_bins + nd;
                        if (!det_mask[nidx] || self->visited[nidx]) {
                            continue;
                        }

                        self->visited[nidx] = 1;
                        self->queue[rear++] = (ArmplClearClusterNode){ nr, nd };
                    }
                }
            }

            self->clusters[cluster_count].peak_r = peak_r;
            self->clusters[cluster_count].peak_d = peak_d;
            self->clusters[cluster_count].peak_power = peak_power;
            cluster_count++;
        }
    }

    qsort(self->clusters, (size_t)cluster_count, sizeof(ArmplClearClusterPeak), compare_cluster_peak_desc);

    found = cluster_count;
    if (found > max_targets) {
        found = max_targets;
    }

    for (int i = 0; i < found; ++i) {
        out[i].distance = get_range_from_bin(self->clusters[i].peak_r, self->fs, self->c);
        out[i].speed = get_velocity_from_bin(self->clusters[i].peak_d, result);
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    *time = sec + nsec * 1e-9;
    return found;
}

void armpl_clear_cluster_destroy(Cluster *base);

static const ClusterOps armpl_clear_ops = {
    .loop = cluster_loop,
    .destroy = armpl_clear_cluster_destroy,
};

Cluster* armpl_clear_cluster_create(const input_t *input, const int rr, const int dr)
{
    ArmplClearCluster *self;

    self = (ArmplClearCluster *)malloc(sizeof(*self));
    if (!self) {
        perror("armpl_clear_cluster malloc");
        return NULL;
    }

    self->base.ops = &armpl_clear_ops;
    self->num_range_bins = input->cfg.num_fasttime_samples;
    self->num_doppler_bins = input->cfg.num_pulses;
    self->total = self->num_range_bins * self->num_doppler_bins;
    self->range_radius = rr;
    self->doppler_radius = dr;

    self->fs = input->cfg.fs_hz;
    self->c = input->cfg.c_mps;

    self->visited  = (uint8_t *)malloc((size_t)self->total * sizeof(uint8_t));
    self->queue    = (ArmplClearClusterNode *)malloc((size_t)self->total * sizeof(ArmplClearClusterNode));
    self->clusters = (ArmplClearClusterPeak *)malloc((size_t)self->total * sizeof(ArmplClearClusterPeak));
    if (!self->visited || !self->queue || !self->clusters) {
        perror("visited / queue / clusters");
        return NULL;
    }

    return (Cluster *)(self);
}

void armpl_clear_cluster_destroy(Cluster *base)
{
    ArmplClearCluster *self = (ArmplClearCluster *)(base);

    if (self->visited) {
        free(self->visited);
    }
    if (self->queue) {
        free(self->queue);
    }
    if (self->clusters) {
        free(self->clusters);
    }
    if (self) {
        free(self);
    }
}

#ifndef MTD_H
#define MTD_H

#include "signal_io.h"

typedef struct {
    void *doppler_map; /* [range_bins x nfft], row-major */
    float *fd_axis;           /* [nfft] */
    float *vel_axis;          /* [nfft] */
    int range_bins;
    int nfft;
} mtd_result_t;

typedef struct MTD MTD;

typedef struct {
    int (*loop)(MTD *self, const void *x, mtd_result_t *result, double *time);
    void (*destroy)(MTD *base, mtd_result_t *result);
} MTDOps;

struct MTD {
    const MTDOps *ops;
};

MTD* mtd_create(const char *backend, const input_t *input, mtd_result_t *result);

#endif

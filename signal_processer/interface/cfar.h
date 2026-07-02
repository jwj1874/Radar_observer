#ifndef CFAR_H
#define CFAR_H

#include "mtd.h"
#include "signal_io.h"

typedef struct CFAR CFAR;

typedef struct {
    int (*loop)(CFAR *self,
                const mtd_result_t *result,
                float *power_map,
                int *det_mask,
                float *threshold_map,
                double *time);
    void (*destroy)(CFAR *base,
                    float **power_map,
                    float **threshold_map,
                    int **det_mask);
} CFAROps;

struct CFAR {
    const CFAROps *ops;
};

CFAR* cfar_create(const char *backend,
                  const char *algo,
                  const input_t *input,
                  int tr,
                  int td,
                  int gr,
                  int gd,
                  float pfa,
                  float **power_map,
                  float **threshold_map,
                  int **det_mask);

#endif

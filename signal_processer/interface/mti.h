#ifndef MTI_H
#define MTI_H

#include "signal_io.h"

typedef struct MTI MTI;

typedef struct {
    int (*loop)(MTI *self, const void *x, void *y, double* time);
    void (*destroy)(MTI *base, void **rxsig_mti);
} MTIOps;

struct MTI {
    const MTIOps *ops;
};

MTI* mti_create(const char *backend, const input_t *input, int o, void **rxsig_mti);

#endif

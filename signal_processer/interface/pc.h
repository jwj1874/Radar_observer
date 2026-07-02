#ifndef PC_H
#define PC_H

#include "signal_io.h"

typedef struct PC PC;

typedef struct {
    int (*loop)(PC *self, const void *x, void *y, double *time);
    void (*destroy)(PC *base, void **rxsig_pc);
} PCOps;

struct PC {
    const PCOps *ops;
};

PC* pc_create(const char *backend, const input_t *input, void **rxsig_pc);

#endif

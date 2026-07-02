#ifndef NE10_MTI_H
#define NE10_MTI_H

#include "mti.h"

typedef struct {
    MTI base;
    int range_bins;
    int num_pulses;
    int order;
} Ne10MTI;

MTI* ne10_mti_create(const input_t *input, int o, void **rxsig_mti);

#endif

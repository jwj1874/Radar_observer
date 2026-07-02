#ifndef FFTW_REPORT_H
#define FFTW_REPORT_H

#include "report.h"

typedef struct {
    Report base;
    input_t saved_input;
} FftwReport;

Report* fftw_report_create(const input_t *input);

#endif

#ifndef NE10_REPORT_H
#define NE10_REPORT_H

#include "report.h"

typedef struct {
    Report base;
    input_t saved_input;
} Ne10Report;

Report* ne10_report_create(const input_t *input);

#endif

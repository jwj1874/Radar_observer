#ifndef ARMPL_REPORT_H
#define ARMPL_REPORT_H

#include "report.h"

typedef struct {
    Report base;
    input_t saved_input;
} ArmplReport;

Report* armpl_report_create(const input_t *input);

#endif

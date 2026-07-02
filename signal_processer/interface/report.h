#ifndef REPORT_H
#define REPORT_H

#include "udp.h"
#include "signal_io.h"

typedef struct Report Report;

typedef struct {
    int (*loop)(Report *self, const sig_processing_data_t *targets,
                int target_count, int max_print, int rp, float angle);
    void (*destroy)(Report *base);
} ReportOps;

struct Report {
    const ReportOps *ops;
};

Report* report_create(const char *backend, const input_t *input);

#endif

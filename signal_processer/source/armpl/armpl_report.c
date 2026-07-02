#include <stdio.h>
#include <stdlib.h>

#include "armpl_report.h"

static void report_loaded_config(const input_t *input)
{
    printf("Loaded config:\n");
    printf("  fc   = %.3f Hz\n", input->cfg.fc_hz);
    printf("  fs   = %.3f Hz\n", input->cfg.fs_hz);
    printf("  PRF  = %.3f Hz\n", input->cfg.prf_hz);
    printf("  pulse width = %.9f s\n", input->cfg.pulsewidth_s);
    printf("  sweep BW    = %.3f Hz\n", input->cfg.sweepbandwidth_hz);
    printf("  pulses = %d\n", input->cfg.num_pulses);
    printf("  fast-time samples = %d\n", input->cfg.num_fasttime_samples);
}

static void report_clustered_targets(const sig_processing_data_t *targets,
                                     int target_count,
                                     int max_print,
                                     float angle)
{
    if (!targets || target_count <= 0 || max_print <= 0) {
        printf("No clustered targets\n");
        return;
    }

    int print_count = target_count;
    if (print_count > max_print) {
        print_count = max_print;
    }

    printf("\n=== Clustered Target Report ===\n");
    printf("Total clustered targets: %d\n", target_count);
    printf("Showing top %d targets\n", print_count);

    for (int i = 0; i < print_count; ++i) {
        printf("[%2d] theta=45.0 deg  phi=%3.6f deg  distance=%10.3f m  speed=%10.3f m/s\n",
               i,
               angle,
               targets[i].distance,
               targets[i].speed);
    }
}

static int report_loop(Report *base, const sig_processing_data_t *targets,
                int target_count, int max_print, int rp, float angle)
{
    ArmplReport *self = (ArmplReport *)base;
    report_loaded_config(&self->saved_input);
    report_clustered_targets(targets, target_count, max_print, angle);
    printf("index: %d\n", rp);
    printf("==================================================================\n");       

    return 0;
}

void armpl_report_destroy(Report *base);

static const ReportOps armpl_ops = {
    .loop = report_loop,
    .destroy = armpl_report_destroy,
};

Report* armpl_report_create(const input_t *input)
{
    ArmplReport *self;
    
    if (!input) {
        perror("input");
        return NULL;
    }
    
    self = (ArmplReport *)malloc(sizeof(*self));
    if (!self) {
        perror("armpl_report malloc");
        return NULL;
    }

    self->base.ops = &armpl_ops;
    self->saved_input.cfg = input->cfg;

    return (Report *)(self);
}

void armpl_report_destroy(Report *base)
{
    ArmplReport *self = (ArmplReport *)(base);

    if (self) {
        free(self);
    }
}


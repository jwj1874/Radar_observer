#ifndef SIGNAL_IO_H
#define SIGNAL_IO_H

#include <stdint.h>

#include "socket.h"

#define MAX_RADAR_CONFIGS 8

typedef struct {
    float fc_hz;
    float fs_hz;
    float prf_hz;
    float pulsewidth_s;
    float sweepbandwidth_hz;
    int num_pulses;
    int num_fasttime_samples;
    float c_mps;
} config_t;

typedef struct{
    uint32_t DwellId;
    float Phi;
    float fc_Hz;
    float fs_Hz;
    float PRF_Hz;
    float PulseWidth;
    float SweepBandwidth;
    uint32_t NumPulse;
    uint32_t NumSample;
}ICDHeader_t;

typedef struct {
    int num_configs;                        /* number of configs loaded from CSV */
    config_t configs[MAX_RADAR_CONFIGS];    /* all configs from CSV */
    int active_config;                      /* index set by signal_io_loop after ICD match */
    config_t cfg;                           /* active config (copy of configs[active_config]) */
    ICDHeader_t *icd_data;
} input_t;

typedef struct SignalIO SignalIO;

typedef struct {
    int (*loop)(SignalIO *self, input_t *out, void **rxsigs);
    void (*destroy)(SignalIO *base, input_t *in, void **rxsigs);
} SignalIOOps;

struct SignalIO {
    const SignalIOOps *ops;
};

SignalIO* signal_io_create(const char *backend,
                           const char *metadata_csv,
                           input_t *out,
                           void **rxsigs,
                           Socket *socket);

#endif

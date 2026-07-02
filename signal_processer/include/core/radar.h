#ifndef RADAR_H
#define RADAR_H

#include "signal_io.h"
#include "pc.h"
#include "mti.h"
#include "mtd.h"
#include "cfar.h"
#include "cluster.h"
#include "udp.h"
#include "send_graph_data.h"
#include "report.h"
#include "socket.h"

typedef struct {
    void *rxsig_pc;
    void *rxsig_mti;

    float *power_map;
    float *threshold_map;
    int *det_mask;

    mtd_result_t result;

    PC *pc;
    MTI *mti;
    MTD *mtd;
    CFAR *cfar;
    Cluster *cluster;
    Report *report;
} RadarInstance;

typedef struct Radar {
    input_t input;
    // pc, mti, mtd, cfar, cluster, dwell
    double sum_process_time[6];
    int sum_dwell_num;

    sig_processing_data_t data[MAX_TARGET_NUM];
    // pc, mti, mtd, cfar, cluster
    double execution_time[5];

    void *rxsigs[MAX_RADAR_CONFIGS];
    RadarInstance instances[MAX_RADAR_CONFIGS];
    int num_instances;

    SignalIO *signal_io;
    Udp *udp;
    SendGraphData *send_graph_data;
} Radar;

int radar_create(Radar *self, const char *metadata_csv, const char *library,
                 Socket *iq,
                 Socket *target,
                 Socket *graph);
int radar_loop(Radar *self);
void radar_destroy(Radar *self);

#endif

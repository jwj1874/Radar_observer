#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef LOOPTIME
#include <time.h>
#endif

#include "radar.h"

#define EXECUTION_TIME_NUM 5

static int radar_library_supported(const char *library)
{
    if (!library) {
        return 1;
    }

#ifdef USE_ARMPL
    if (strcmp(library, "armpl") == 0) {
        return 1;
    }
#endif
#ifdef USE_FFTW
    if (strcmp(library, "fftw") == 0) {
        return 1;
    }
#endif
#ifdef USE_NE10
    if (strcmp(library, "ne10") == 0) {
        return 1;
    }
#endif

    return 0;
}

int radar_create(Radar *self, const char *metadata_csv, const char *library,
                 Socket *iq,
                 Socket *target,
                 Socket *graph)
{
    memset(self, 0, sizeof(*self));

    if (!radar_library_supported(library)) {
        fprintf(stderr, "unsupported radar library: %s\n", library);
        return -1;
    }

    self->signal_io = signal_io_create(library, metadata_csv, &self->input, self->rxsigs, iq);
    if (!self->signal_io) {
        perror("signal_io");
        return -2;
    }

    self->num_instances = self->input.num_configs;

    for (int i = 0; i < self->num_instances; i++) {
        RadarInstance *inst = &self->instances[i];

        self->input.cfg = self->input.configs[i];

        inst->pc = pc_create(library, &self->input, &inst->rxsig_pc);
        if (!inst->pc) {
            fprintf(stderr, "pc_create failed for config %d\n", i);
            return -3;
        }
        inst->mti = mti_create(library, &self->input, 1, &inst->rxsig_mti);
        if (!inst->mti) {
            fprintf(stderr, "mti_create failed for config %d\n", i);
            return -4;
        }
        inst->mtd = mtd_create(library, &self->input, &inst->result);
        if (!inst->mtd) {
            fprintf(stderr, "mtd_create failed for config %d\n", i);
            return -5;
        }
        inst->cfar = cfar_create(library,
                                 "cfar",
                                 &self->input,
                                 16, 8, 4, 2, 1e-11,
                                 &inst->power_map,
                                 &inst->threshold_map,
                                 &inst->det_mask);
        if (!inst->cfar) {
            fprintf(stderr, "cfar_create failed for config %d\n", i);
            return -6;
        }
        inst->cluster = cluster_create(library, &self->input, 2, 2);
        if (!inst->cluster) {
            fprintf(stderr, "cluster_create failed for config %d\n", i);
            return -7;
        }
#ifdef DEBUG
        inst->report = report_create(library, &self->input);
        if (!inst->report) {
            fprintf(stderr, "report_create failed for config %d\n", i);
            return -8;
        }
#endif
    }

    self->udp = udp_create(library, target);
    if (!self->udp) {
        perror("udp");
        return -9;
    }
    self->send_graph_data = send_graph_data_create(library, "tcp", graph);
    if (!self->send_graph_data) {
        perror("send_graph_data");
        return -10;
    }
    return 0;
}

int radar_loop(Radar *self)
{
#ifdef LOOPTIME
    struct timespec start, end;
    long sec, nsec;
    double time;
    
    clock_gettime(CLOCK_MONOTONIC, &start);
#endif
    int ret;
    int found;
    double sum_time = 0;
    RadarInstance *inst;

    ret = self->signal_io->ops->loop(self->signal_io, &self->input, self->rxsigs);
    if (ret < 0) {
        fprintf(stderr, "signal_io_loop failed: %d\n", ret);
        return ret;
    }

    inst = &self->instances[self->input.active_config];

    ret = inst->pc->ops->loop(inst->pc,
                              self->rxsigs[self->input.active_config],
                              inst->rxsig_pc,
                              &self->execution_time[0]);
    if (ret < 0) {
        fprintf(stderr, "pc_loop failed: %d\n", ret);
        return ret;
    }
    ret = inst->mti->ops->loop(inst->mti,
                               inst->rxsig_pc,
                               inst->rxsig_mti,
                               &self->execution_time[1]);
    if (ret < 0) {
        fprintf(stderr, "mti_loop failed: %d\n", ret);
        return ret;
    }
    ret = inst->mtd->ops->loop(inst->mtd,
                               inst->rxsig_mti,
                               &inst->result,
                               &self->execution_time[2]);
    if (ret < 0) {
        fprintf(stderr, "mtd_loop failed: %d\n", ret);
        return ret;
    }
    ret = inst->cfar->ops->loop(inst->cfar,
                                &inst->result,
                                inst->power_map,
                                inst->det_mask,
                                inst->threshold_map,
                                &self->execution_time[3]);
    if (ret < 0) {
        fprintf(stderr, "cfar_loop failed: %d\n", ret);
        return ret;
    }
    found = inst->cluster->ops->loop(inst->cluster,
                                     inst->det_mask,
                                     inst->power_map,
                                     self->data,
                                     MAX_TARGET_NUM,
                                     &inst->result,
                                     &self->execution_time[4]);
    if (found < 0) {
        fprintf(stderr, "cluster_loop failed: %d\n", found);
        return found;
    }
    ret = self->udp->ops->loop(self->udp,
                               self->input.icd_data->DwellId,
                               found,
                               self->data,
                               (const double *)self->execution_time,
                               self->input.icd_data->Phi);
    if (ret < 0) {
        fprintf(stderr, "udp_loop failed: %d\n", ret);
        return ret;
    }
    ret = self->send_graph_data->ops->loop(self->send_graph_data,
                                           self->input.icd_data->DwellId,
                                           self->input.cfg.num_fasttime_samples,
                                           self->input.cfg.num_pulses,
                                           self->rxsigs[self->input.active_config],
                                           inst->rxsig_pc,
                                           inst->power_map,
                                           inst->threshold_map,
                                           inst->det_mask);
    if (ret < 0) {
        fprintf(stderr, "send_graph_data_loop failed: %d\n", ret);
        return ret;
    }
#ifdef LOOPTIME
    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    time = sec + nsec * 1e-9;
    printf("Loop Time: %.9f ms\n", time * 1000.0f);
#endif
#ifdef DEBUG
    self->sum_process_time[0] += self->execution_time[0];
    self->sum_process_time[1] += self->execution_time[1];
    self->sum_process_time[2] += self->execution_time[2];
    self->sum_process_time[3] += self->execution_time[3];
    self->sum_process_time[4] += self->execution_time[4];
    sum_time += (self->execution_time[0] + self->execution_time[1] + self->execution_time[2] +
                 self->execution_time[3] + self->execution_time[4]);
    self->sum_process_time[5] += sum_time;
    self->sum_dwell_num++;
    printf("-------current avg time-------\n"
       "Avg pc time: %f ms\n"
       "Avg mti time: %f ms\n"
       "Avg mtd time: %f ms\n"
       "Avg cfar time: %f ms\n"
       "Avg cluster time: %f ms\n"
       "Avg total time: %f ms\n",
       self->sum_process_time[0] / (double)self->sum_dwell_num * 1000,
       self->sum_process_time[1] / (double)self->sum_dwell_num * 1000,
       self->sum_process_time[2] / (double)self->sum_dwell_num * 1000,
       self->sum_process_time[3] / (double)self->sum_dwell_num * 1000,
       self->sum_process_time[4] / (double)self->sum_dwell_num * 1000,
       self->sum_process_time[5] / (double)self->sum_dwell_num * 1000);
    ret = inst->report->ops->loop(inst->report,
                                  self->data,
                                  found,
                                  MAX_TARGET_NUM,
                                  self->input.icd_data->DwellId,
                                  self->input.icd_data->Phi);
    if (ret < 0) {
        fprintf(stderr, "report_loop failed: %d\n", ret);
        return ret;
    }
#endif
    return 0;
}

void radar_destroy(Radar *self)
{
    if (!self) {
        return;
    }
    if (self->send_graph_data) {
        self->send_graph_data->ops->destroy(self->send_graph_data);
        self->send_graph_data = NULL;
    }
    if (self->udp) {
        self->udp->ops->destroy(self->udp);
        self->udp = NULL;
    }
    for (int i = 0; i < self->num_instances; i++) {
        RadarInstance *inst = &self->instances[i];
        if (inst->cluster) {
            inst->cluster->ops->destroy(inst->cluster);
            inst->cluster = NULL;
        }
        if (inst->cfar) {
            inst->cfar->ops->destroy(inst->cfar,
                                     &inst->power_map,
                                     &inst->threshold_map,
                                     &inst->det_mask);
            inst->cfar = NULL;
        }
        if (inst->mtd) {
            inst->mtd->ops->destroy(inst->mtd, &inst->result);
            inst->mtd = NULL;
        }
        if (inst->mti) {
            inst->mti->ops->destroy(inst->mti, &inst->rxsig_mti);
            inst->mti = NULL;
        }
        if (inst->pc) {
            inst->pc->ops->destroy(inst->pc, &inst->rxsig_pc);
            inst->pc = NULL;
        }
#ifdef DEBUG
        if (inst->report) {
            inst->report->ops->destroy(inst->report);
            inst->report = NULL;
        }
#endif
    }
    if (self->signal_io) {
        self->signal_io->ops->destroy(self->signal_io, &self->input, self->rxsigs);
        self->signal_io = NULL;
    }
}

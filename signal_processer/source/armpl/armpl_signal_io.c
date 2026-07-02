#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <complex.h>
#include <fftw3.h>
#include <omp.h>
#include <errno.h>
#include <time.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include "armpl_signal_io.h"

static void trim_trailing(char *s)
{
    size_t len;

    if (!s) {
        return;
    }

    len = strlen(s);
    while (len > 0) {
        char ch = s[len - 1];
        if (ch == '\n' || ch == '\r' || ch == ' ' || ch == '\t') {
            s[len - 1] = '\0';
            len--;
        } else {
            break;
        }
    }
}

static char *trim_leading(char *s)
{
    if (!s) {
        return s;
    }

    while (*s && isspace((unsigned char)*s)) {
        s++;
    }
    return s;
}

/*
 * Parses a CSV file containing one or more radar configs separated by lines
 * starting with "---". Single-config files (no separator) work unchanged.
 */
static int load_metadata_multi(const char *filename,
                                config_t *configs, int max_configs,
                                int *num_configs)
{
    FILE *fp = NULL;
    char line[MAX_LINE_LEN];
    int ci = 0;

    if (!filename || !configs || !num_configs || max_configs <= 0) {
        return -1;
    }

    configs[0].c_mps = 299792458.0f;

    fp = fopen(filename, "r");
    if (!fp) {
        return -2;
    }

    while (fgets(line, sizeof(line), fp)) {
        char *p = trim_leading(line);
        trim_trailing(p);

        if (*p == '\0') {
            continue;
        }

        if (strncmp(p, "---", 3) == 0) {
            ci++;
            if (ci >= max_configs) {
                break;
            }
            configs[ci].c_mps = 299792458.0f;
            continue;
        }

        char *comma = strchr(p, ',');
        if (!comma) {
            continue;
        }

        *comma = '\0';
        char *key   = trim_leading(p);
        trim_trailing(key);
        char *value = trim_leading(comma + 1);
        trim_trailing(value);

        config_t *cfg = &configs[ci];

        if (strcmp(key, "fc_Hz") == 0) {
            cfg->fc_hz = (float)strtod(value, NULL);
        } else if (strcmp(key, "fs_Hz") == 0) {
            cfg->fs_hz = (float)strtod(value, NULL);
        } else if (strcmp(key, "PRF_Hz") == 0) {
            cfg->prf_hz = (float)strtod(value, NULL);
        } else if (strcmp(key, "PulseWidth_s") == 0) {
            cfg->pulsewidth_s = (float)strtod(value, NULL);
        } else if (strcmp(key, "SweepBandwidth_Hz") == 0) {
            cfg->sweepbandwidth_hz = (float)strtod(value, NULL);
        } else if (strcmp(key, "NumPulses") == 0) {
            cfg->num_pulses = (int)strtol(value, NULL, 10);
        } else if (strcmp(key, "NumFastTimeSamples") == 0) {
            cfg->num_fasttime_samples = (int)strtol(value, NULL, 10);
        }
    }

    fclose(fp);
    *num_configs = ci + 1;

    for (int i = 0; i < *num_configs; i++) {
        if (configs[i].fc_hz <= 0.0f ||
            configs[i].fs_hz <= 0.0f ||
            configs[i].prf_hz <= 0.0f ||
            configs[i].num_pulses <= 0 ||
            configs[i].num_fasttime_samples <= 0) {
            fprintf(stderr, "armpl_signal_io: invalid config[%d]\n", i);
            return -3;
        }
    }

    return 0;
}

static int load_bin_to_double_array(ICDHeader_t *out, float *out_buf,
                                    uint32_t *offset_buf,
                                    size_t count,
                                    int sock_fd,
                                    uint32_t header_size,
                                    struct timespec *start)
{
#ifdef DEBUG
    int is_next_of_recv_first = 0;
#endif
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);

    uint32_t received_packet_count = 0;
    uint32_t total_packets = 0;
    uint8_t packet_raw[1500];

    size_t total_expected_bytes = count * sizeof(float);
#ifdef DEBUG
    printf("\n[DEBUG] Receive start: expected data size: %zu bytes\n", total_expected_bytes);
#endif
    while (1) {
        ssize_t n = recvfrom(sock_fd, packet_raw, sizeof(packet_raw), 0,
                             (struct sockaddr *)&client_addr, &addr_len);
#ifdef DEBUG
        if (is_next_of_recv_first == 0) {
            clock_gettime(CLOCK_MONOTONIC, start);
            is_next_of_recv_first = 1;
        }
#endif
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            perror("[ERROR] recvfrom failed");
            return -1;
        }

        uint32_t *header_ptr = (uint32_t *)packet_raw;

        uint32_t curr_dwell_id = ntohl(header_ptr[0]);
        uint32_t curr_id       = ntohl(header_ptr[1]);
        uint32_t curr_count    = ntohl(header_ptr[2]);
        uint32_t curr_payload  = ntohl(header_ptr[3]);
        uint32_t curr_fsize    = ntohl(header_ptr[4]);

        offset_buf[0] = curr_dwell_id;
        offset_buf[1] = curr_id;
        offset_buf[2] = curr_count;
        offset_buf[3] = curr_payload;
        offset_buf[4] = curr_fsize;
#ifdef DEBUG
        if (curr_id % 500 == 0 || curr_id == 0xFFFFFFFF) {
            printf("[RECV] DWELL ID: %u | curr ID: %u | total packets %u | Payload Size: %ld\t",
                   curr_dwell_id, curr_id, total_packets, n - 24);
            printf("receive data size: %ld\n", n - header_size);
        }
#endif
        uint8_t *payload_ptr = packet_raw + header_size;

        if (curr_id == 0xFFFFFFFF) {
            memcpy(out, payload_ptr, sizeof(ICDHeader_t));
            memset(out_buf, 0, total_expected_bytes);
            received_packet_count = 0;
            total_packets = 0;
            continue;
        } else {
            if (total_packets == 0)
                total_packets = curr_count;

            size_t write_pos_bytes = (size_t)curr_id * PACKET_PAYLOAD;
            size_t data_len        = (size_t)(n - header_size);

            if (write_pos_bytes + data_len <= total_expected_bytes) {
                memcpy((uint8_t *)out_buf + write_pos_bytes, payload_ptr, data_len);
            } else {
                printf("[ERROR] Memory Overflow! ID:%u\n", curr_id);
            }
            received_packet_count++;
        }

        if (total_packets > 0 && received_packet_count >= total_packets) {
#ifdef DEBUG
            printf("[SUCCESS] All packets received (%u/%u)\n", received_packet_count, total_packets);
#endif
            break;
        }
    }
#ifdef DEBUG
    printf("\n");
    printf("====================ICD_HEADER info====================\n");
    printf("dwell id: %u\n", out->DwellId);
    printf("Phi: %f\n", out->Phi);
    printf("fc_Hz: %f\n", out->fc_Hz);
    printf("fs_Hz: %f\n", out->fs_Hz);
    printf("PRF_Hz: %f\n", out->PRF_Hz);
    printf("PulseWidth: %f\n", out->PulseWidth);
    printf("SweepBandwidth: %f\n", out->SweepBandwidth);
    printf("NumPulse: %u\n", out->NumPulse);
    printf("NumSample: %u\n", out->NumSample);
    printf("=======================================================\n");
    printf("\n");
#endif
    return 0;
}

static int armpl_signal_io_loop(SignalIO *base, input_t *out, void **rxsigs)
{
    struct timespec start;
#ifdef DEBUG
    struct timespec end;
    long sec, nsec;
    double times;
#endif
    ArmplSignalIO *self = (ArmplSignalIO *)base;
    int ret, matched, rows, cols;
    size_t complex_count;

    if (!out) {
        return -1;
    }

    ret = load_bin_to_double_array(out->icd_data, self->max_raw_buf, self->offset,
                                   self->max_total_count,
                                   self->socket->sock_fd, self->header_size, &start);
    if (ret < 0) {
        return -2;
    }

    /* Match received ICD header to a loaded config by NumPulse and NumSample. */
    matched = -1;
    for (int i = 0; i < out->num_configs; i++) {
        if ((int)out->icd_data->NumPulse      == out->configs[i].num_pulses            &&
            (int)out->icd_data->NumSample     == out->configs[i].num_fasttime_samples  &&
            out->icd_data->fc_Hz              == out->configs[i].fc_hz                 &&
            out->icd_data->fs_Hz              == out->configs[i].fs_hz                 &&
            out->icd_data->PRF_Hz             == out->configs[i].prf_hz                &&
            out->icd_data->PulseWidth         == out->configs[i].pulsewidth_s          &&
            out->icd_data->SweepBandwidth     == out->configs[i].sweepbandwidth_hz) {
            matched = i;
            break;
        }
    }
    if (matched < 0) {
        fprintf(stderr, "[WARN] No config match for NumPulse=%u NumSample=%u fc=%.0f fs=%.0f PRF=%.0f PW=%e BW=%.0f\n",
                out->icd_data->NumPulse, out->icd_data->NumSample,
                out->icd_data->fc_Hz, out->icd_data->fs_Hz, out->icd_data->PRF_Hz,
                out->icd_data->PulseWidth, out->icd_data->SweepBandwidth);
        return -3;
    }

    out->active_config = matched;
    out->cfg           = out->configs[matched];

    rows          = out->cfg.num_fasttime_samples;
    cols          = out->cfg.num_pulses;
    complex_count = (size_t)rows * (size_t)cols;

    (void)complex_count;

    for (int p = 0; p < cols; p++) {
        for (int s = 0; s < rows; s++) {
            size_t idx  = (size_t)p * (size_t)rows + (size_t)s;
            size_t bidx = 2u * idx;
            ((fftwf_complex *)rxsigs[out->active_config])[idx] =
                self->max_raw_buf[bidx] + self->max_raw_buf[bidx + 1] * I;
        }
    }
#ifdef DEBUG
    clock_gettime(CLOCK_MONOTONIC, &end);
    sec   = end.tv_sec  - start.tv_sec;
    nsec  = end.tv_nsec - start.tv_nsec;
    times = sec + nsec * 1e-9;
    printf("Download Time: %.9f ms\n", times * 1000.0f);
#endif
    return 0;
}

void armpl_signal_io_destroy(SignalIO *base, input_t *in, void **rxsigs);

static const SignalIOOps armpl_ops = {
    .loop    = armpl_signal_io_loop,
    .destroy = armpl_signal_io_destroy,
};

SignalIO* armpl_signal_io_create(const char *metadata_csv, input_t *out, void **rxsigs, Socket *socket)
{
    ArmplSignalIO *self;
    int num_configs;
    size_t max_total_count = 0;

    if (!metadata_csv || !out || !socket || socket->sock_fd < 0) {
        perror("metadata_csv / out / socket");
        return NULL;
    }

    self = (ArmplSignalIO *)malloc(sizeof(*self));
    if (!self) {
        perror("armpl_signal_io malloc");
        return NULL;
    }
    memset(self, 0, sizeof(*self));

    self->base.ops   = &armpl_ops;
    self->header_size = sizeof(ArmplPacketHeader);
    self->socket      = socket;

    if (load_metadata_multi(metadata_csv, out->configs, MAX_RADAR_CONFIGS, &num_configs) < 0) {
        perror("metadata");
        return NULL;
    }
    out->num_configs  = num_configs;

    for (int i = 0; i < num_configs; i++) {
        size_t count = (size_t)out->configs[i].num_fasttime_samples *
                       (size_t)out->configs[i].num_pulses;
        size_t raw   = count * 2u;
        if (raw > max_total_count) {
            max_total_count = raw;
        }
        rxsigs[i] = (void *)fftwf_malloc(sizeof(fftwf_complex) * count);
        if (!rxsigs[i]) {
            perror("rxsig malloc");
            return NULL;
        }
    }

    self->max_total_count = max_total_count;
    self->max_raw_buf     = (float *)malloc(sizeof(float) * max_total_count);
    if (!self->max_raw_buf) {
        perror("max_raw_buf malloc");
        return NULL;
    }

    out->icd_data = (ICDHeader_t *)malloc(sizeof(ICDHeader_t));
    if (!out->icd_data) {
        perror("icd_data malloc");
        return NULL;
    }

    out->cfg           = out->configs[0];
    out->active_config = 0;

    return (SignalIO *)self;
}

void armpl_signal_io_destroy(SignalIO *base, input_t *in, void **rxsigs)
{
    ArmplSignalIO *self = (ArmplSignalIO *)base;

    if (!self) {
        return;
    }

    for (int i = 0; i < in->num_configs; i++) {
        if (rxsigs[i]) {
            fftwf_free(rxsigs[i]);
            rxsigs[i] = NULL;
        }
    }

    if (self->max_raw_buf) {
        free(self->max_raw_buf);
        self->max_raw_buf = NULL;
    }

    if (in) {
        memset(&in->cfg, 0, sizeof(in->cfg));
        if (in->icd_data) {
            free(in->icd_data);
            in->icd_data = NULL;
        }
    }

    free(self);
}

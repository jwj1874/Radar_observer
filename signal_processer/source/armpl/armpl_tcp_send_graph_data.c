#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <errno.h>
#include <time.h>

#include "armpl_tcp_send_graph_data.h"

static void write_u32(uint8_t *buf, uint32_t val)
{
    buf[0] = (val >> 24) & 0xFF;
    buf[1] = (val >> 16) & 0xFF;
    buf[2] = (val >>  8) & 0xFF;
    buf[3] = (val      ) & 0xFF;
}

static void write_f32(uint8_t *buf, float val)
{
    uint32_t u;
    memcpy(&u, &val, sizeof(uint32_t));
    write_u32(buf, u);
}

static void write_i32(uint8_t *buf, int val)
{
    uint32_t u;
    memcpy(&u, &val, sizeof(uint32_t));
    write_u32(buf, u);
}

static int send_all(int fd, const uint8_t *buf, size_t len)
{
    size_t total = 0;
    ssize_t n;

    while (total < len) {
        n = send(fd, buf + total, len - total, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("send");
            return -1;
        }
        if (n == 0) {
            fprintf(stderr, "send returned 0\n");
            return -1;
        }
        total += (size_t)n;
    }

    return 0;
}

static int serialize_header(uint8_t *buf, uint32_t dwell_id)
{
    int offset = 0;
    write_u32(buf + offset, ARMPL_TCP_MAGIC); offset += 4;
    write_u32(buf + offset, dwell_id); offset += 4;
    write_u32(buf + offset, ARMPL_TCP_TX_FASTTIME); offset += 4;
    write_u32(buf + offset, ARMPL_TCP_TX_PULSES); offset += 4;
    return offset;
}

static inline float calc_power_from_rxsig(const fftwf_complex x)
{
    const float re = creal(x);
    const float im = cimag(x);
    return re * re + im * im;
}

static inline void get_src_block_range(uint32_t dst_ft, uint32_t dst_pl,
                                       uint32_t dst_fasttime, uint32_t dst_pulses,
                                       uint32_t src_fasttime, uint32_t src_pulses,
                                       uint32_t *ft_start, uint32_t *ft_end,
                                       uint32_t *pl_start, uint32_t *pl_end)
{
    *ft_start = (uint64_t)dst_ft * src_fasttime / dst_fasttime;
    *ft_end = (uint64_t)(dst_ft + 1) * src_fasttime / dst_fasttime;
    *pl_start = (uint64_t)dst_pl * src_pulses / dst_pulses;
    *pl_end = (uint64_t)(dst_pl + 1) * src_pulses / dst_pulses;

    if (*ft_end <= *ft_start) *ft_end = *ft_start + 1;
    if (*pl_end <= *pl_start) *pl_end = *pl_start + 1;
    if (*ft_end > src_fasttime) *ft_end = src_fasttime;
    if (*pl_end > src_pulses) *pl_end = src_pulses;
}

static float pooled_rxsig_power_mean_pulse_range(uint32_t dst_ft, uint32_t dst_pl,
                                                 uint32_t dst_fasttime, uint32_t dst_pulses,
                                                 uint32_t src_fasttime, uint32_t src_pulses,
                                                 fftwf_complex *rxsig)
{
    uint32_t ft_start, ft_end, pl_start, pl_end;
    uint32_t count;
    uint32_t idx;
    uint32_t sft, spl;
    float sum;

    get_src_block_range(dst_ft, dst_pl,
                        dst_fasttime, dst_pulses,
                        src_fasttime, src_pulses,
                        &ft_start, &ft_end, &pl_start, &pl_end);

    sum = 0.0f;
    count = 0;

    for (sft = ft_start; sft < ft_end; ++sft) {
        for (spl = pl_start; spl < pl_end; ++spl) {
            idx = spl * src_fasttime + sft;   // [pulse][range]
            sum += calc_power_from_rxsig(rxsig[idx]);
            ++count;
        }
    }

    return (count > 0) ? (sum / (float)count) : 0.0f;
}

static float pooled_rxsig_power_mean(uint32_t dst_ft, uint32_t dst_pl,
                                     uint32_t dst_fasttime, uint32_t dst_pulses,
                                     uint32_t src_fasttime, uint32_t src_pulses,
                                     const fftwf_complex *rxsig)
{
    uint32_t ft_start, ft_end, pl_start, pl_end;
    uint32_t count;
    uint32_t idx;
    uint32_t sft, spl;
    float sum;

    get_src_block_range(dst_ft, dst_pl,
                        dst_fasttime, dst_pulses,
                        src_fasttime, src_pulses,
                        &ft_start, &ft_end, &pl_start, &pl_end);

    sum = 0.0f;
    count = 0;
    for (sft = ft_start; sft < ft_end; ++sft) {
        for (spl = pl_start; spl < pl_end; ++spl) {
            idx = sft * src_pulses + spl;
            sum += (float)calc_power_from_rxsig(rxsig[idx]);
            ++count;
        }
    }

    return (count > 0) ? (sum / (float)count) : 0.0f;
}

static float pooled_f32_mean(uint32_t dst_ft, uint32_t dst_pl,
                             uint32_t dst_fasttime, uint32_t dst_pulses,
                             uint32_t src_fasttime, uint32_t src_pulses,
                             const float *src)
{
    uint32_t ft_start, ft_end, pl_start, pl_end;
    uint32_t count;
    uint32_t idx;
    uint32_t sft, spl;
    float sum;

    get_src_block_range(dst_ft, dst_pl,
                        dst_fasttime, dst_pulses,
                        src_fasttime, src_pulses,
                        &ft_start, &ft_end, &pl_start, &pl_end);

    sum = 0.0f;
    count = 0;
    for (sft = ft_start; sft < ft_end; ++sft) {
        for (spl = pl_start; spl < pl_end; ++spl) {
            idx = sft * src_pulses + spl;
            sum += src[idx];
            ++count;
        }
    }

    return (count > 0) ? (sum / (float)count) : 0.0f;
}

static int pooled_det_mask_value(uint32_t dst_ft, uint32_t dst_pl,
                                 uint32_t dst_fasttime, uint32_t dst_pulses,
                                 uint32_t src_fasttime, uint32_t src_pulses,
                                 const int *det_mask)
{
    uint32_t ft_start, ft_end, pl_start, pl_end;
    uint32_t idx;
    uint32_t sft, spl;

    get_src_block_range(dst_ft, dst_pl,
                        dst_fasttime, dst_pulses,
                        src_fasttime, src_pulses,
                        &ft_start, &ft_end, &pl_start, &pl_end);

    for (sft = ft_start; sft < ft_end; ++sft) {
        for (spl = pl_start; spl < pl_end; ++spl) {
            idx = sft * src_pulses + spl;
            if (det_mask[idx] != 0) {
                return 1;
            }
        }
    }

    return 0;
}

static int send_graph_data_loop(SendGraphData *base, uint32_t dwell_id, uint32_t num_fasttime, uint32_t num_pulses,
                                const void *rxsig, const void *pc_map,
                                const float *power_map, const float *threshold_map, const int *det_mask)
{
#ifdef DEBUG
    struct timespec start, end;
    long sec, nsec;
    double elapsed;
    clock_gettime(CLOCK_MONOTONIC, &start);
#endif
    ArmplTcpSendGraphData *self = (ArmplTcpSendGraphData *)base;
    uint32_t src_fasttime, src_pulses, tx_map_count;
    uint32_t ft, pl, dst_idx;
    uint8_t *buf_rxsig, *buf_pc, *buf_power, *buf_thresh, *buf_det;

    if (!self->socket || self->socket->sock_fd < 0) {
        return -1;
    }

    if (!rxsig || !pc_map || !power_map || !threshold_map || !det_mask) {
        return -1;
    }

    src_fasttime = num_fasttime;
    src_pulses = num_pulses;
    tx_map_count = ARMPL_TCP_TX_FASTTIME * ARMPL_TCP_TX_PULSES;

    /* Set pointers for the five map sections. */
    buf_rxsig = self->tmp + tx_map_count * 4u * 0u;
    buf_pc = self->tmp + tx_map_count * 4u * 1u;
    buf_power = self->tmp + tx_map_count * 4u * 2u;
    buf_thresh = self->tmp + tx_map_count * 4u * 3u;
    buf_det = self->tmp + tx_map_count * 4u * 4u;

    serialize_header(self->header, dwell_id);
    if (send_all(self->socket->sock_fd, self->header, ARMPL_TCP_HEADER_SIZE) < 0) {
        return -2;
    }

    for (ft = 0; ft < ARMPL_TCP_TX_FASTTIME; ++ft) {
        for (pl = 0; pl < ARMPL_TCP_TX_PULSES; ++pl) {
            dst_idx = ft * ARMPL_TCP_TX_PULSES + pl;
    
            write_f32(buf_rxsig + dst_idx * 4u,
                      pooled_rxsig_power_mean_pulse_range(ft, pl,
                          ARMPL_TCP_TX_FASTTIME, ARMPL_TCP_TX_PULSES,
                          src_fasttime, src_pulses, (fftwf_complex *)rxsig));

            write_f32(buf_pc + dst_idx * 4u,
                      pooled_rxsig_power_mean(ft, pl,
                          ARMPL_TCP_TX_FASTTIME, ARMPL_TCP_TX_PULSES,
                          src_fasttime, src_pulses, (fftwf_complex *)pc_map));

            write_f32(buf_power + dst_idx * 4u,
                      pooled_f32_mean(ft, pl,
                          ARMPL_TCP_TX_FASTTIME, ARMPL_TCP_TX_PULSES,
                          src_fasttime, src_pulses, power_map));

            write_f32(buf_thresh + dst_idx * 4u,
                      pooled_f32_mean(ft, pl,
                          ARMPL_TCP_TX_FASTTIME, ARMPL_TCP_TX_PULSES,
                          src_fasttime, src_pulses, threshold_map));

            write_i32(buf_det + dst_idx * 4u,
                      pooled_det_mask_value(ft, pl,
                          ARMPL_TCP_TX_FASTTIME, ARMPL_TCP_TX_PULSES,
                          src_fasttime, src_pulses, det_mask));
        }
    }

    if (send_all(self->socket->sock_fd, self->tmp, (size_t)tx_map_count * 4u * 5u) < 0) {
        return -2;
    }
#ifdef DEBUG
    clock_gettime(CLOCK_MONOTONIC, &end);
    sec = end.tv_sec  - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    elapsed = (double)sec + (double)nsec * 1e-9;
    printf("TCP Send Time: %.9f ms\n", elapsed * 1000.0f);
#endif
    return 0;
}

void send_graph_data_destroy(SendGraphData* base);

static const SendGraphDataOps armpl_ops = {
    .loop = send_graph_data_loop,
    .destroy = send_graph_data_destroy,
};

SendGraphData* armpl_tcp_send_graph_data_create(Socket *socket)
{
    uint32_t tx_map_count;
    ArmplTcpSendGraphData *self;

    if (!socket || socket->sock_fd < 0) {
        perror("armpl_send_graph_data socket");
        return NULL;
    }

    self = (ArmplTcpSendGraphData *)malloc(sizeof(*self));
    if (!self) {
        perror("armpl_send_graph_data malloc");
        return NULL;
    }

    self->base.ops = &armpl_ops;
    self->socket = socket;
    tx_map_count = ARMPL_TCP_TX_FASTTIME * ARMPL_TCP_TX_PULSES;
    self->tmp = (uint8_t *)malloc((size_t)tx_map_count * 4u * 5u);
    if (!self->tmp) {
        perror("tmp malloc");
        return NULL;
    }

    return (SendGraphData *)(self);
}

void send_graph_data_destroy(SendGraphData* base)
{
    ArmplTcpSendGraphData *self = (ArmplTcpSendGraphData *)(base);

    if (!self) {
        return;
    }

    if (self->tmp) {
        free(self->tmp);
    }

    free(self);
}

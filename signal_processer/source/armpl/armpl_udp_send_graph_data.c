#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <time.h>

#include "armpl_udp_send_graph_data.h"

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

static inline float calc_power_from_rxsig(const fftwf_complex x)
{
    const float re = crealf(x);
    const float im = cimagf(x);
    return re * re + im * im;
}

static inline void get_src_block_range(uint32_t dst_ft, uint32_t dst_pl,
                                       uint32_t dst_fasttime, uint32_t dst_pulses,
                                       uint32_t src_fasttime, uint32_t src_pulses,
                                       uint32_t *ft_start, uint32_t *ft_end,
                                       uint32_t *pl_start, uint32_t *pl_end)
{
    *ft_start = (uint64_t)dst_ft * src_fasttime / dst_fasttime;
    *ft_end   = (uint64_t)(dst_ft + 1) * src_fasttime / dst_fasttime;
    *pl_start = (uint64_t)dst_pl * src_pulses / dst_pulses;
    *pl_end   = (uint64_t)(dst_pl + 1) * src_pulses / dst_pulses;

    if (*ft_end <= *ft_start) *ft_end = *ft_start + 1;
    if (*pl_end <= *pl_start) *pl_end = *pl_start + 1;
    if (*ft_end > src_fasttime) *ft_end = src_fasttime;
    if (*pl_end > src_pulses)   *pl_end = src_pulses;
}

static float pooled_rxsig_power_mean_pulse_range(uint32_t dst_ft, uint32_t dst_pl,
                                                 uint32_t dst_fasttime, uint32_t dst_pulses,
                                                 uint32_t src_fasttime, uint32_t src_pulses,
                                                 const fftwf_complex *rxsig)
{
    uint32_t ft_start, ft_end, pl_start, pl_end, sft, spl, count;
    float sum = 0.0f;
    count = 0;

    get_src_block_range(dst_ft, dst_pl, dst_fasttime, dst_pulses,
                        src_fasttime, src_pulses,
                        &ft_start, &ft_end, &pl_start, &pl_end);

    for (sft = ft_start; sft < ft_end; ++sft) {
        for (spl = pl_start; spl < pl_end; ++spl) {
            sum += calc_power_from_rxsig(rxsig[spl * src_fasttime + sft]);
            ++count;
        }
    }
    return (count > 0) ? (sum / (double)count) : 0.0f;
}

static float pooled_rxsig_power_mean(uint32_t dst_ft, uint32_t dst_pl,
                                     uint32_t dst_fasttime, uint32_t dst_pulses,
                                     uint32_t src_fasttime, uint32_t src_pulses,
                                     const fftwf_complex *rxsig)
{
    uint32_t ft_start, ft_end, pl_start, pl_end, sft, spl, count;
    float sum = 0.0f;
    count = 0;

    get_src_block_range(dst_ft, dst_pl, dst_fasttime, dst_pulses,
                        src_fasttime, src_pulses,
                        &ft_start, &ft_end, &pl_start, &pl_end);

    for (sft = ft_start; sft < ft_end; ++sft) {
        for (spl = pl_start; spl < pl_end; ++spl) {
            sum += calc_power_from_rxsig(rxsig[sft * src_pulses + spl]);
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
    uint32_t ft_start, ft_end, pl_start, pl_end, sft, spl, count;
    float sum = 0.0f;
    count = 0;

    get_src_block_range(dst_ft, dst_pl, dst_fasttime, dst_pulses,
                        src_fasttime, src_pulses,
                        &ft_start, &ft_end, &pl_start, &pl_end);

    for (sft = ft_start; sft < ft_end; ++sft) {
        for (spl = pl_start; spl < pl_end; ++spl) {
            sum += src[sft * src_pulses + spl];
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
    uint32_t ft_start, ft_end, pl_start, pl_end, sft, spl;

    get_src_block_range(dst_ft, dst_pl, dst_fasttime, dst_pulses,
                        src_fasttime, src_pulses,
                        &ft_start, &ft_end, &pl_start, &pl_end);

    for (sft = ft_start; sft < ft_end; ++sft) {
        for (spl = pl_start; spl < pl_end; ++spl) {
            if (det_mask[sft * src_pulses + spl] != 0)
                return 1;
        }
    }
    return 0;
}

/* Serialises udp_graph_hdr_t into buf in network byte order. */
static void fill_udp_hdr(uint8_t *buf, uint32_t frame_id, uint32_t total_payload,
                          uint16_t chunk_id, uint16_t total_chunks, uint16_t payload_size)
{
    uint32_t u32;
    uint16_t u16;

    u32 = htonl(frame_id);      memcpy(buf + 0,  &u32, 4);
    u32 = htonl(total_payload); memcpy(buf + 4,  &u32, 4);
    u16 = htons(chunk_id);      memcpy(buf + 8,  &u16, 2);
    u16 = htons(total_chunks);  memcpy(buf + 10, &u16, 2);
    u16 = htons(payload_size);  memcpy(buf + 12, &u16, 2);
    memset(buf + 14, 0, 2);
}

/* Serialises graph_data_hdr_t into buf in network byte order. */
static void fill_data_hdr(uint8_t *buf, uint32_t frame_id, uint32_t num_fasttime,
                           uint32_t num_pulses, uint32_t num_maps, uint32_t total_bytes)
{
    write_u32(buf + 0,  frame_id);
    write_u32(buf + 4,  num_fasttime);
    write_u32(buf + 8,  num_pulses);
    write_u32(buf + 12, num_maps);
    write_u32(buf + 16, total_bytes);
    write_u32(buf + 20, 0u);
}

static int send_all(ArmplUdpSendGraphData *self, uint32_t dwell_id,
                    uint32_t total_bytes, uint32_t num_chunks)
{
    struct sockaddr *dst_addr = (struct sockaddr *)&self->socket->addr;
    socklen_t addr_len = self->socket->addr_len;

    /* Metadata packet: udp_graph_hdr_t + graph_data_hdr_t as payload. */
    fill_udp_hdr(self->meta_buf, dwell_id, total_bytes,
                 ARMPL_UDP_CHUNK_ID_META, (uint16_t)num_chunks,
                 (uint16_t)sizeof(ArmplUdpGraphDataHdr));
    fill_data_hdr(self->meta_buf + ARMPL_UDP_GRAPH_HDR_SIZE,
                  dwell_id, ARMPL_UDP_TX_FASTTIME, ARMPL_UDP_TX_PULSES, 5u, total_bytes);
    if (sendto(self->socket->sock_fd, self->meta_buf, sizeof(self->meta_buf), 0,
               dst_addr, addr_len) < 0) {
        perror("sendto meta");
        return -2;
    }

    /* Data packets: build mmsghdr array then send in one batch. */
    for (uint32_t i = 0; i < num_chunks; ++i) {
        uint32_t offset      = i * ARMPL_UDP_PACKET_PAYLOAD;
        uint16_t chunk_bytes = (offset + ARMPL_UDP_PACKET_PAYLOAD <= total_bytes)
                               ? (uint16_t)ARMPL_UDP_PACKET_PAYLOAD
                               : (uint16_t)(total_bytes - offset);

        fill_udp_hdr(self->s_hdr_bufs[i], dwell_id, total_bytes,
                     (uint16_t)i, (uint16_t)num_chunks, chunk_bytes);

        self->s_iovs[i][0].iov_base = self->s_hdr_bufs[i];
        self->s_iovs[i][0].iov_len  = ARMPL_UDP_GRAPH_HDR_SIZE;
        self->s_iovs[i][1].iov_base = self->tmp + offset;
        self->s_iovs[i][1].iov_len  = chunk_bytes;

        memset(&self->s_msgs[i].msg_hdr, 0, sizeof(self->s_msgs[i].msg_hdr));
        self->s_msgs[i].msg_hdr.msg_name    = dst_addr;
        self->s_msgs[i].msg_hdr.msg_namelen = addr_len;
        self->s_msgs[i].msg_hdr.msg_iov     = self->s_iovs[i];
        self->s_msgs[i].msg_hdr.msg_iovlen  = 2;
        self->s_msgs[i].msg_len             = 0;
    }

    uint32_t sent = 0;
    while (sent < num_chunks) {
        int r = sendmmsg(self->socket->sock_fd,
                         self->s_msgs + sent,
                         num_chunks - sent, 0);
        if (r < 0) {
            if (errno == EINTR) continue;
            perror("sendmmsg");
            return -3;
        }
        sent += (uint32_t)r;
    }

    return 0;
}

static int send_graph_data_loop(SendGraphData *base, uint32_t dwell_id,
                                uint32_t num_fasttime, uint32_t num_pulses,
                                const void *rxsig, const void *pc_map,
                                const float *power_map, const float *threshold_map,
                                const int *det_mask)
{
#ifdef DEBUG
    struct timespec ts_start, ts_end;
    clock_gettime(CLOCK_MONOTONIC, &ts_start);
#endif
    ArmplUdpSendGraphData *self = (ArmplUdpSendGraphData *)base;

    if (!self->socket || self->socket->sock_fd < 0)                    return -1;
    if (!rxsig || !pc_map || !power_map || !threshold_map || !det_mask) return -1;

    const uint32_t total_bytes = ARMPL_UDP_TX_MAP_BYTES;
    const uint32_t num_chunks  = ARMPL_UDP_MAX_CHUNKS;
    const uint32_t tx_count    = ARMPL_UDP_TX_FASTTIME * ARMPL_UDP_TX_PULSES;
    int ret = 0;

    uint8_t *buf_rxsig  = self->tmp + tx_count * 4u * 0u;
    uint8_t *buf_pc     = self->tmp + tx_count * 4u * 1u;
    uint8_t *buf_power  = self->tmp + tx_count * 4u * 2u;
    uint8_t *buf_thresh = self->tmp + tx_count * 4u * 3u;
    uint8_t *buf_det    = self->tmp + tx_count * 4u * 4u;

    for (uint32_t ft = 0; ft < ARMPL_UDP_TX_FASTTIME; ++ft) {
        for (uint32_t pl = 0; pl < ARMPL_UDP_TX_PULSES; ++pl) {
            uint32_t dst = ft * ARMPL_UDP_TX_PULSES + pl;

            write_f32(buf_rxsig  + dst * 4u,
                      pooled_rxsig_power_mean_pulse_range(ft, pl,
                          ARMPL_UDP_TX_FASTTIME, ARMPL_UDP_TX_PULSES, num_fasttime, num_pulses,
                          (const fftwf_complex *)rxsig));

            write_f32(buf_pc     + dst * 4u,
                      pooled_rxsig_power_mean(ft, pl,
                          ARMPL_UDP_TX_FASTTIME, ARMPL_UDP_TX_PULSES, num_fasttime, num_pulses,
                          (const fftwf_complex *)pc_map));

            write_f32(buf_power  + dst * 4u,
                      pooled_f32_mean(ft, pl,
                          ARMPL_UDP_TX_FASTTIME, ARMPL_UDP_TX_PULSES, num_fasttime, num_pulses,
                          power_map));

            write_f32(buf_thresh + dst * 4u,
                      pooled_f32_mean(ft, pl,
                          ARMPL_UDP_TX_FASTTIME, ARMPL_UDP_TX_PULSES, num_fasttime, num_pulses,
                          threshold_map));

            write_i32(buf_det    + dst * 4u,
                      pooled_det_mask_value(ft, pl,
                          ARMPL_UDP_TX_FASTTIME, ARMPL_UDP_TX_PULSES, num_fasttime, num_pulses,
                          det_mask));
        }
    }

    ret = send_all(self, dwell_id, total_bytes, num_chunks);
#ifdef DEBUG
    clock_gettime(CLOCK_MONOTONIC, &ts_end);
    long sec  = ts_end.tv_sec  - ts_start.tv_sec;
    long nsec = ts_end.tv_nsec - ts_start.tv_nsec;
    printf("UDP graph send time: %.9f ms\n", ((double)sec + nsec * 1e-9) * 1000.0f);
#endif
    return ret;
}

static void send_graph_data_destroy(SendGraphData *base);

static const SendGraphDataOps armpl_ops = {
    .loop    = send_graph_data_loop,
    .destroy = send_graph_data_destroy,
};

SendGraphData* armpl_udp_send_graph_data_create(Socket *socket)
{
    ArmplUdpSendGraphData *self;

    if (!socket || socket->sock_fd < 0) {
        perror("armpl_send_graph_data socket");
        return NULL;
    }

    self = (ArmplUdpSendGraphData *)malloc(sizeof(*self));
    if (!self) {
        perror("armpl_send_graph_data malloc");
        return NULL;
    }

    self->base.ops = &armpl_ops;
    self->socket   = socket;

    self->tmp = (uint8_t *)malloc(ARMPL_UDP_TX_MAP_BYTES);
    if (!self->tmp) {
        perror("tmp malloc");
        free(self);
        return NULL;
    }

    return (SendGraphData *)self;
}

void send_graph_data_destroy(SendGraphData *base)
{
    ArmplUdpSendGraphData *self = (ArmplUdpSendGraphData *)base;

    if (!self)
        return;

    if (self->tmp)
        free(self->tmp);

    free(self);
}

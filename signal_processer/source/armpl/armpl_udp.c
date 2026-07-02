#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

#include "armpl_udp.h"

/* Write a uint32_t value to a big-endian buffer. */
static void write_u32(uint8_t *buf, uint32_t val)
{
    buf[0] = (val >> 24) & 0xFF;
    buf[1] = (val >> 16) & 0xFF;
    buf[2] = (val >>  8) & 0xFF;
    buf[3] = (val      ) & 0xFF;
}

/* Write a float value to a big-endian buffer. */
static void write_f32(uint8_t *buf, float val)
{
    uint32_t tmp;
    memcpy(&tmp, &val, sizeof(uint32_t));
    write_u32(buf, tmp);
}

/* Write a uint64_t value to a big-endian buffer. */
static void write_u64(uint8_t *buf, uint64_t val)
{
    buf[0] = (val >> 56) & 0xFF;
    buf[1] = (val >> 48) & 0xFF;
    buf[2] = (val >> 40) & 0xFF;
    buf[3] = (val >> 32) & 0xFF;
    buf[4] = (val >> 24) & 0xFF;
    buf[5] = (val >> 16) & 0xFF;
    buf[6] = (val >>  8) & 0xFF;
    buf[7] = (val      ) & 0xFF;
}

/* Write a double value to a big-endian buffer. */
static void write_f64(uint8_t *buf, double val)
{
    uint64_t tmp;
    memcpy(&tmp, &val, sizeof(uint64_t));
    write_u64(buf, tmp);
}

static int serialize_meta(const meta_data_t *meta, uint8_t *buf, int start_offset)
{
    int offset = start_offset;
    write_u32(buf + offset, meta->dwell_id);   offset += 4;
    write_u32(buf + offset, meta->target_num); offset += 4;
    write_f32(buf + offset, meta->theta);      offset += 4;
    write_f32(buf + offset, meta->phi);        offset += 4;
    write_f64(buf + offset, meta->pc_time);   offset += 8;
    write_f64(buf + offset, meta->mti_time); offset += 8;
    write_f64(buf + offset, meta->mtd_time);   offset += 8;
    write_f64(buf + offset, meta->cfar_time); offset += 8;
    write_f64(buf + offset, meta->cluster_time);   offset += 8;
    return offset;
}

static int serialize_data(const sig_processing_data_t *data, uint8_t *buf, int start_offset)
{
    int offset = start_offset;
    write_f32(buf + offset, data->distance);   offset += 4;
    write_f32(buf + offset, data->speed);      offset += 4;
    return offset;
}

static int udp_loop(Udp *base, const int rp, const int found, const sig_processing_data_t *data,
             const double *execution_time, float angle)
{
#ifdef DEBUG
    struct timespec start, end;
    long sec, nsec;
    double times;
    clock_gettime(CLOCK_MONOTONIC, &start);
#endif
    ArmplUdp *self = (ArmplUdp *)base;
    uint8_t buf[PACKET_SIZE];
    int len = 0;
    meta_data_t meta;

    if (!self->socket || self->socket->sock_fd < 0 || !data) {
        return -1;
    }
    
    meta.dwell_id = rp;
    meta.target_num = found;
    meta.theta = 45.0f;
    meta.phi = angle;
    meta.pc_time = execution_time[0];
    meta.mti_time = execution_time[1];
    meta.mtd_time = execution_time[2];
    meta.cfar_time = execution_time[3];
    meta.cluster_time = execution_time[4];

    len = serialize_meta(&meta, buf, len);
    for(uint32_t i = 0; i < meta.target_num; ++i) {
        len = serialize_data(data + i, buf, len);
    }

    ssize_t sent = sendto(self->socket->sock_fd, buf, len, 0, (struct sockaddr *)&self->socket->addr, self->socket->addr_len);
    if (sent < 0) {
        perror("sendto");
        return -2;
    }
#ifdef DEBUG  
    clock_gettime(CLOCK_MONOTONIC, &end);       
    sec = end.tv_sec - start.tv_sec;
    nsec = end.tv_nsec - start.tv_nsec;
    times = sec + nsec * 1e-9;
    printf("UDP Send Time: %.9f ms\n", times * 1000.0f);
#endif
    return 0;
}

void armpl_udp_destroy(Udp *base);

static const UdpOps armpl_ops = {
    .loop = udp_loop,
    .destroy = armpl_udp_destroy,
};

Udp* armpl_udp_create(Socket *socket)
{
    ArmplUdp *self;

    if (!socket || socket->sock_fd < 0) {
        perror("armpl_udp socket");
        return NULL;
    }

    self = (ArmplUdp *)malloc(sizeof(*self));
    if (!self) {
        perror("armpl_udp malloc");
        return NULL;
    }

    self->base.ops = &armpl_ops;
    self->socket = socket;

    return (Udp *)(self);
}

void armpl_udp_destroy(Udp *base)
{
    ArmplUdp *self = (ArmplUdp *)(base);

    if (self) {
        free(self);
    }
}

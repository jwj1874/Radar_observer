#ifndef FFTW_UDP_SEND_GRAPH_DATA_H
#define FFTW_UDP_SEND_GRAPH_DATA_H

#include <arpa/inet.h>
#include <sys/socket.h>
#include <stdint.h>
#include <complex.h>
#include <fftw3.h>

#include "send_graph_data.h"

#define FFTW_UDP_TX_FASTTIME         (256u)
#define FFTW_UDP_TX_PULSES           (128u)
#define FFTW_UDP_PACKET_PAYLOAD      (1400u)
#define FFTW_UDP_TX_MAP_BYTES        (FFTW_UDP_TX_FASTTIME * FFTW_UDP_TX_PULSES * 4u * 5u)
#define FFTW_UDP_MAX_CHUNKS          ((FFTW_UDP_TX_MAP_BYTES + FFTW_UDP_PACKET_PAYLOAD - 1u) / FFTW_UDP_PACKET_PAYLOAD)
#define FFTW_UDP_GRAPH_HDR_SIZE      (16u)
#define FFTW_UDP_CHUNK_ID_META       (0xFFFFu)

typedef struct {
    uint32_t frame_id;
    uint32_t total_payload_size;
    uint16_t chunk_id;
    uint16_t total_chunks;
    uint16_t payload_size;
    uint16_t reserved;
} FftwUdpGraphHdr;

typedef struct {
    uint32_t frame_id;
    uint32_t num_fasttime;
    uint32_t num_pulses;
    uint32_t num_maps;
    uint32_t total_bytes;
    uint32_t reserved;
} FftwUdpGraphDataHdr;

typedef struct {
    SendGraphData  base;
    Socket        *socket;
    uint8_t       *tmp;
    uint8_t        s_hdr_bufs[FFTW_UDP_MAX_CHUNKS][FFTW_UDP_GRAPH_HDR_SIZE];
    struct iovec   s_iovs[FFTW_UDP_MAX_CHUNKS][2];
    struct mmsghdr s_msgs[FFTW_UDP_MAX_CHUNKS];
    uint8_t        meta_buf[FFTW_UDP_GRAPH_HDR_SIZE + sizeof(FftwUdpGraphDataHdr)];
} FftwUdpSendGraphData;

SendGraphData* fftw_udp_send_graph_data_create(Socket *socket);

#endif /* FFTW_UDP_SEND_GRAPH_DATA_H */

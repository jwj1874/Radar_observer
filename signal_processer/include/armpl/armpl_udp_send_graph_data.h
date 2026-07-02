#ifndef ARMPL_UDP_SEND_GRAPH_DATA_H
#define ARMPL_UDP_SEND_GRAPH_DATA_H

#include <arpa/inet.h>
#include <sys/socket.h>
#include <stdint.h>
#include <complex.h>
#include <fftw3.h>

#include "send_graph_data.h"

#define ARMPL_UDP_TX_FASTTIME         (256u)
#define ARMPL_UDP_TX_PULSES           (128u)
#define ARMPL_UDP_PACKET_PAYLOAD      (1400u)
#define ARMPL_UDP_TX_MAP_BYTES        (ARMPL_UDP_TX_FASTTIME * ARMPL_UDP_TX_PULSES * 4u * 5u)
#define ARMPL_UDP_MAX_CHUNKS          ((ARMPL_UDP_TX_MAP_BYTES + ARMPL_UDP_PACKET_PAYLOAD - 1u) / ARMPL_UDP_PACKET_PAYLOAD)
#define ARMPL_UDP_GRAPH_HDR_SIZE  (16u)
#define ARMPL_UDP_CHUNK_ID_META       (0xFFFFu)

typedef struct {
    uint32_t frame_id;
    uint32_t total_payload_size;
    uint16_t chunk_id;
    uint16_t total_chunks;
    uint16_t payload_size;
    uint16_t reserved;
} ArmplUdpGraphHdr;

typedef struct {
    uint32_t frame_id;
    uint32_t num_fasttime;
    uint32_t num_pulses;
    uint32_t num_maps;
    uint32_t total_bytes;
    uint32_t reserved;
} ArmplUdpGraphDataHdr;

typedef struct {
    SendGraphData  base;
    Socket        *socket;
    uint8_t       *tmp;
    uint8_t        s_hdr_bufs[ARMPL_UDP_MAX_CHUNKS][ARMPL_UDP_GRAPH_HDR_SIZE];
    struct iovec   s_iovs[ARMPL_UDP_MAX_CHUNKS][2];
    struct mmsghdr s_msgs[ARMPL_UDP_MAX_CHUNKS];
    uint8_t meta_buf[ARMPL_UDP_GRAPH_HDR_SIZE + sizeof(ArmplUdpGraphDataHdr)];
} ArmplUdpSendGraphData;

SendGraphData* armpl_udp_send_graph_data_create(Socket *socket);

#endif /* ARMPL_UDP_SEND_GRAPH_DATA_H */

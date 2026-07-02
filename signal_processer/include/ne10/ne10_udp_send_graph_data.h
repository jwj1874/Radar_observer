#ifndef NE10_UDP_SEND_GRAPH_DATA_H
#define NE10_UDP_SEND_GRAPH_DATA_H

#include <arpa/inet.h>
#include <sys/socket.h>
#include <stdint.h>
#include <NE10.h>

#include "send_graph_data.h"

#define NE10_UDP_TX_FASTTIME         (256u)
#define NE10_UDP_TX_PULSES           (128u)
#define NE10_UDP_PACKET_PAYLOAD      (1400u)
#define NE10_UDP_TX_MAP_BYTES        (NE10_UDP_TX_FASTTIME * NE10_UDP_TX_PULSES * 4u * 5u)
#define NE10_UDP_MAX_CHUNKS          ((NE10_UDP_TX_MAP_BYTES + NE10_UDP_PACKET_PAYLOAD - 1u) / NE10_UDP_PACKET_PAYLOAD)
#define NE10_UDP_GRAPH_HDR_SIZE      (16u)
#define NE10_UDP_CHUNK_ID_META       (0xFFFFu)

typedef struct {
    uint32_t frame_id;
    uint32_t total_payload_size;
    uint16_t chunk_id;
    uint16_t total_chunks;
    uint16_t payload_size;
    uint16_t reserved;
} Ne10UdpGraphHdr;

typedef struct {
    uint32_t frame_id;
    uint32_t num_fasttime;
    uint32_t num_pulses;
    uint32_t num_maps;
    uint32_t total_bytes;
    uint32_t reserved;
} Ne10UdpGraphDataHdr;

typedef struct {
    SendGraphData  base;
    Socket        *socket;
    uint8_t       *tmp;
    uint8_t        s_hdr_bufs[NE10_UDP_MAX_CHUNKS][NE10_UDP_GRAPH_HDR_SIZE];
    struct iovec   s_iovs[NE10_UDP_MAX_CHUNKS][2];
    struct mmsghdr s_msgs[NE10_UDP_MAX_CHUNKS];
    uint8_t        meta_buf[NE10_UDP_GRAPH_HDR_SIZE + sizeof(Ne10UdpGraphDataHdr)];
} Ne10UdpSendGraphData;

SendGraphData* ne10_udp_send_graph_data_create(Socket *socket);

#endif /* NE10_UDP_SEND_GRAPH_DATA_H */

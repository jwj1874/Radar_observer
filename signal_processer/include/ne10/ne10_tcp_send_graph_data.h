#ifndef NE10_TCP_SEND_GRAPH_DATA_H
#define NE10_TCP_SEND_GRAPH_DATA_H

#include <NE10.h>

#include "send_graph_data.h"

#define NE10_TCP_TX_FASTTIME (256u)
#define NE10_TCP_TX_PULSES   (128u)
#define NE10_TCP_MAGIC       (0xDEADBEEFu)
#define NE10_TCP_HEADER_SIZE (16)

typedef struct {
    uint32_t dwell_id;
    uint32_t num_fasttime;
    uint32_t num_pulses;
    uint32_t nfft;
} Ne10TcpGraphDataMeta;

typedef struct {
    SendGraphData base;
    Socket *socket;
    uint8_t *tmp;
    uint8_t header[NE10_TCP_HEADER_SIZE];
} Ne10TcpSendGraphData;

SendGraphData* ne10_tcp_send_graph_data_create(Socket *socket);

#endif /* NE10_TCP_SEND_GRAPH_DATA_H */

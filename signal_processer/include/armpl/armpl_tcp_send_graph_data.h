#ifndef ARMPL_TCP_SEND_GRAPH_DATA_H
#define ARMPL_TCP_SEND_GRAPH_DATA_H

#include <complex.h>
#include <fftw3.h>

#include "send_graph_data.h"

#define ARMPL_TCP_TX_FASTTIME (256u)
#define ARMPL_TCP_TX_PULSES (128u)
#define ARMPL_TCP_MAGIC (0xDEADBEEFu)
#define ARMPL_TCP_HEADER_SIZE  (16)

typedef struct {
    uint32_t dwell_id;
    uint32_t num_fasttime;
    uint32_t num_pulses;
    uint32_t nfft;
} ArmplTcpGraphDataMeta;

typedef struct {
    SendGraphData base;
    Socket *socket;
    uint8_t *tmp;
    uint8_t header[ARMPL_TCP_HEADER_SIZE];
} ArmplTcpSendGraphData;

SendGraphData* armpl_tcp_send_graph_data_create(Socket *socket);

#endif /* ARMPL_TCP_SEND_GRAPH_DATA_H */

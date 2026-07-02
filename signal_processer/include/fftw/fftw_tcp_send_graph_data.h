#ifndef FFTW_TCP_SEND_GRAPH_DATA_H
#define FFTW_TCP_SEND_GRAPH_DATA_H

#include <complex.h>
#include <fftw3.h>

#include "send_graph_data.h"

#define FFTW_TCP_TX_FASTTIME (256u)
#define FFTW_TCP_TX_PULSES   (128u)
#define FFTW_TCP_MAGIC       (0xDEADBEEFu)
#define FFTW_TCP_HEADER_SIZE (16)

typedef struct {
    uint32_t dwell_id;
    uint32_t num_fasttime;
    uint32_t num_pulses;
    uint32_t nfft;
} FftwTcpGraphDataMeta;

typedef struct {
    SendGraphData base;
    Socket *socket;
    uint8_t *tmp;
    uint8_t header[FFTW_TCP_HEADER_SIZE];
} FftwTcpSendGraphData;

SendGraphData* fftw_tcp_send_graph_data_create(Socket *socket);

#endif /* FFTW_TCP_SEND_GRAPH_DATA_H */

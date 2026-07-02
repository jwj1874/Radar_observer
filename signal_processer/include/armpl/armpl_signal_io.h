#ifndef ARMPL_SIGNAL_IO_H
#define ARMPL_SIGNAL_IO_H

#include "signal_io.h"

#define MAX_LINE_LEN 65536
#define PACKET_PAYLOAD 1400

typedef struct {
    uint32_t dwell;
    uint32_t packet_id;     // Packet fragment index.
    uint32_t packet_count;  // Total packet count.
    uint32_t payload;       // Payload size of this packet in bytes.
    uint32_t file_size;     // Total file size.
    uint32_t reserved;
} ArmplPacketHeader;

typedef struct {
    SignalIO base;
    float *max_raw_buf;                     /* sized for largest config */
    size_t max_total_count;                 /* element count of max_raw_buf */
    uint32_t offset[6];
    Socket *socket;
    uint32_t header_size;
} ArmplSignalIO;

SignalIO* armpl_signal_io_create(const char *metadata_csv,
                                 input_t *out,
                                 void **rxsigs,
                                 Socket *socket);

#endif

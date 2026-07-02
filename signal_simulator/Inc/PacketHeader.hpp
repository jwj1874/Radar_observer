#pragma once

#include <cstdint>
#include <cstddef>

constexpr std::size_t MAX_PAYLOAD_SIZE = 1400;

#pragma pack(push, 1)
struct PacketHeader{
    uint32_t Dwell_id;
    uint32_t packet_id;
    uint32_t total_size;
    uint32_t payload_size;
    uint32_t file_size;
    uint32_t reserved; //8byte padding때문에
};
#pragma pack(pop)

struct ICDHeader{
    uint32_t DwellId;
    uint32_t Phi;
    uint32_t fc_Hz;
    uint32_t fs_Hz;
    uint32_t PRF_Hz;
    uint32_t PulseWidth;
    uint32_t SweepBandwidth;
    uint32_t NumPulse;
    uint32_t NumSample;
};

static_assert(sizeof(PacketHeader) == 24, "PacketHeader must be 24 bytes");
static_assert(sizeof(PacketHeader) % 8 == 0, "PacketHeader must be 8-byte aligned");
static_assert(MAX_PAYLOAD_SIZE % 8 == 0, "MAX_PAYLOAD_SIZE must be 8-byte aligned");


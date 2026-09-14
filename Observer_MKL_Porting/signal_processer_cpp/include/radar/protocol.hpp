#pragma once

#include <cstdint>

// same wire format as signal_simulator's PacketHeader.hpp / the old
// ArmplPacketHeader. Has to stay byte-identical or signal_simulator won't
// talk to this thing.
namespace radar::protocol {

constexpr std::size_t kMaxPayloadSize = 1400; // PACKET_PAYLOAD / MAX_PAYLOAD_SIZE
constexpr std::uint32_t kIcdPacketId = 0xFFFFFFFFu; // marks an ICD-header packet

#pragma pack(push, 1)
struct WirePacketHeader {
    std::uint32_t dwell_id;
    std::uint32_t packet_id;     // fragment index, or kIcdPacketId for ICD header
    std::uint32_t packet_count;  // total fragments for this dwell's IQ payload
    std::uint32_t payload_size;  // bytes carried in this packet
    std::uint32_t file_size;     // total IQ byte count for this dwell
    std::uint32_t reserved;      // sequence number on the sender side, unused here
};

// mirrors ICDHeader_t field for field. PacketStreamer sends this as a raw
// memcpy (no byte swapping per field), so don't reorder anything here.
struct WireIcdHeader {
    std::uint32_t dwell_id;
    float phi;
    float fc_hz;
    float fs_hz;
    float prf_hz;
    float pulsewidth_s;
    float sweepbandwidth_hz;
    std::uint32_t num_pulse;
    std::uint32_t num_sample;
};
#pragma pack(pop)

static_assert(sizeof(WirePacketHeader) == 24, "WirePacketHeader must be 24 bytes");
static_assert(sizeof(WireIcdHeader) == 36, "WireIcdHeader must be 36 bytes");

} // namespace radar::protocol

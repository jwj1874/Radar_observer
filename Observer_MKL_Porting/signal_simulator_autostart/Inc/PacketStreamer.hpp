#pragma once

#include "UdpSender.hpp"
#include "PacketHandler.hpp"
#include "PacketHeader.hpp"

#include <cstdint>
#include <cstddef>

class PacketStreamer {
private:
    UdpSender& sender_;
    uint32_t dwell_duration_us_;
    static uint32_t seq_;

    void sendICDHeader(uint32_t dwellId, const ICDHeader* header);
    void sendDwell(uint32_t dwellId, const uint8_t* dwellData, size_t dwellSize);

public:
    explicit PacketStreamer(UdpSender& sender, uint32_t dwell_duration_us);

    void send(PacketHandler& handler);
};
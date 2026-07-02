#include "PacketStreamer.hpp"

#include <array>
#include <cstring>
#include <stdexcept>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#include <chrono>
#include <thread>
#include <iostream>
uint32_t PacketStreamer::seq_ = 0;

PacketStreamer::PacketStreamer(UdpSender& sender, uint32_t dwell_duration_us)
    : sender_(sender), dwell_duration_us_(dwell_duration_us)
{
}

void PacketStreamer::send(PacketHandler& handler)
{
    const size_t numDwell = handler.getNumDwell();
    const size_t dwellSize = handler.getIQSize();

    const auto DWELL_PERIOD = std::chrono::microseconds(dwell_duration_us_);

    auto nextStartTime = std::chrono::steady_clock::now();

    for (uint32_t dwellId = 0; dwellId < numDwell; ++dwellId) {

        std::this_thread::sleep_until(nextStartTime);

        ICDHeader* icd = handler.getICDHeader(dwellId);
        float* dwellAddr = handler.getIQAddr(dwellId);

        if (!icd || !dwellAddr) {
            throw std::runtime_error("invalid dwell data");
        }

        // 1. ICD 먼저 전송 (dwell마다!)
        sendICDHeader(dwellId, icd);

        // 2. IQ 데이터 전송
        const uint8_t* dwellByteAddr =
            reinterpret_cast<const uint8_t*>(dwellAddr);

        sendDwell(dwellId, dwellByteAddr, dwellSize);

        nextStartTime += DWELL_PERIOD;

        auto endTime = std::chrono::steady_clock::now();
        if (endTime > nextStartTime) {
            auto overrun =
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    endTime - nextStartTime
                ).count();

            std::cerr << "[WARN] dwell " << dwellId
                      << " overrun: " << overrun << " ms\n";

            nextStartTime = endTime + DWELL_PERIOD;
        }
    }
}

void PacketStreamer::sendICDHeader(uint32_t dwellId,
                                   const ICDHeader* header)
{
    PacketHeader packetHeader{};

    packetHeader.Dwell_id     = htonl(dwellId);

    // 이걸로 ICD 패킷 구분
    packetHeader.packet_id    = htonl(UINT32_MAX);

    packetHeader.total_size   = htonl(1);
    packetHeader.payload_size = htonl(sizeof(ICDHeader));
    packetHeader.file_size    = htonl(sizeof(ICDHeader));
    packetHeader.reserved     = htonl(seq_++);

    std::array<iovec, 2> iov{};

    iov[0].iov_base = &packetHeader;
    iov[0].iov_len  = sizeof(PacketHeader);

    iov[1].iov_base = const_cast<ICDHeader*>(header);
    iov[1].iov_len  = sizeof(ICDHeader);

    mmsghdr msg{};
    msg.msg_hdr.msg_name =
        const_cast<sockaddr*>(
            reinterpret_cast<const sockaddr*>(sender_.receiverAddr())
        );

    msg.msg_hdr.msg_namelen = sender_.receiverAddrLen();
    msg.msg_hdr.msg_iov = iov.data();
    msg.msg_hdr.msg_iovlen = 2;

    int sentCount = sendmmsg(sender_.socketFd(), &msg, 1, 0);

    if (sentCount != 1) {
        throw std::runtime_error("ICD send failed");
    }
}

void PacketStreamer::sendDwell(uint32_t dwellId,
                               const uint8_t* dwellData,
                               size_t dwellSize)
{
    constexpr int BATCH_SIZE = 64;

    if (dwellData == nullptr) {
        throw std::runtime_error("null dwell data");
    }

    if (dwellSize == 0) {
        throw std::runtime_error("empty dwell data");
    }

    if (dwellSize > UINT32_MAX) {
        throw std::runtime_error("dwell size exceeds uint32_t range");
    }

    const uint32_t dwellSize32 = static_cast<uint32_t>(dwellSize);

    const uint32_t totalPacketCount =
        static_cast<uint32_t>(
            (dwellSize + MAX_PAYLOAD_SIZE - 1) / MAX_PAYLOAD_SIZE
        );

    uint32_t packetId = 0;

    while (packetId < totalPacketCount) {
        int batchCount = 0;

        std::array<PacketHeader, BATCH_SIZE> headers{};
        std::array<std::array<iovec, 2>, BATCH_SIZE> iovs{};
        std::array<mmsghdr, BATCH_SIZE> msgs{};

        for (; batchCount < BATCH_SIZE && packetId < totalPacketCount;
             ++batchCount, ++packetId) {

            const uint32_t offset = packetId * MAX_PAYLOAD_SIZE;
            const uint32_t remain = dwellSize32 - offset;

            const uint32_t payloadSize =
                remain > MAX_PAYLOAD_SIZE ? MAX_PAYLOAD_SIZE : remain;

            headers[batchCount].Dwell_id     = htonl(dwellId);
            headers[batchCount].packet_id    = htonl(packetId);
            headers[batchCount].total_size   = htonl(totalPacketCount);
            headers[batchCount].payload_size = htonl(payloadSize);
            headers[batchCount].file_size    = htonl(dwellSize32);
            headers[batchCount].reserved     = htonl(seq_++);

            iovs[batchCount][0].iov_base = &headers[batchCount];
            iovs[batchCount][0].iov_len  = sizeof(PacketHeader);

            iovs[batchCount][1].iov_base =
                const_cast<uint8_t*>(dwellData + offset);
            iovs[batchCount][1].iov_len = payloadSize;

            msgs[batchCount].msg_hdr.msg_name =
                const_cast<sockaddr*>(
                    reinterpret_cast<const sockaddr*>(sender_.receiverAddr())
                );

            msgs[batchCount].msg_hdr.msg_namelen = sender_.receiverAddrLen();
            msgs[batchCount].msg_hdr.msg_iov = iovs[batchCount].data();
            msgs[batchCount].msg_hdr.msg_iovlen = 2;
        }

        int sentCount = sendmmsg(sender_.socketFd(),
                                 msgs.data(),
                                 batchCount,
                                 0);

        if (sentCount < 0) {
            throw std::runtime_error("sendmmsg failed while sending dwell data");
        }

        if (sentCount != batchCount) {
            throw std::runtime_error("partial send while sending dwell data");
        }
    }
}

#pragma once

#include <cstdint>
#include <span>
#include <sys/types.h> // ssize_t

namespace radar {

// bound, receive-only UDP socket. Closes itself in the destructor so I
// don't have to remember a matching cleanup call everywhere this gets used.
class UdpServerSocket {
public:
    explicit UdpServerSocket(std::uint16_t listen_port);
    ~UdpServerSocket();

    UdpServerSocket(const UdpServerSocket&) = delete;
    UdpServerSocket& operator=(const UdpServerSocket&) = delete;

    UdpServerSocket(UdpServerSocket&& other) noexcept;
    UdpServerSocket& operator=(UdpServerSocket&& other) noexcept;

    // blocking, just wraps recvfrom(). -1 + errno on error.
    ssize_t receive(std::span<std::uint8_t> buffer);

    int fd() const;

private:
    int fd_ = -1;
};

} // namespace radar

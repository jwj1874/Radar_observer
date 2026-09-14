#include "radar/udp_socket.hpp"

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

namespace radar {

UdpServerSocket::UdpServerSocket(std::uint16_t listen_port)
{
    fd_ = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd_ < 0) {
        throw std::runtime_error("UdpServerSocket: socket() failed: " + std::string(std::strerror(errno)));
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(listen_port);

    if (::bind(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(fd_);
        throw std::runtime_error("UdpServerSocket: bind() failed on port " +
                                  std::to_string(listen_port) + ": " + std::strerror(errno));
    }

    // default recv buffer (net.core.rmem_default, ~208KB usually) is way too
    // small for a dwell -- one dwell can be several MB, sent as thousands of
    // fragments in fast sendmmsg() bursts. bump it up; the kernel just clamps
    // to net.core.rmem_max if this is more than it allows, so no harm in asking.
    constexpr int kRequestedRcvBuf = 8 * 1024 * 1024;
    ::setsockopt(fd_, SOL_SOCKET, SO_RCVBUF, &kRequestedRcvBuf, sizeof(kRequestedRcvBuf));
}

UdpServerSocket::~UdpServerSocket()
{
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

UdpServerSocket::UdpServerSocket(UdpServerSocket&& other) noexcept : fd_(other.fd_)
{
    other.fd_ = -1;
}

UdpServerSocket& UdpServerSocket::operator=(UdpServerSocket&& other) noexcept
{
    if (this != &other) {
        if (fd_ >= 0) {
            ::close(fd_);
        }
        fd_ = other.fd_;
        other.fd_ = -1;
    }
    return *this;
}

ssize_t UdpServerSocket::receive(std::span<std::uint8_t> buffer)
{
    return ::recvfrom(fd_, buffer.data(), buffer.size(), 0, nullptr, nullptr);
}

int UdpServerSocket::fd() const
{
    return fd_;
}

} // namespace radar

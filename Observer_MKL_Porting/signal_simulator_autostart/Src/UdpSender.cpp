#include "UdpSender.hpp"

#include <stdexcept>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>

UdpSender::UdpSender(const std::string& ip, uint16_t port)
    : sockFd_(-1)
{
    sockFd_ = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockFd_ == -1) {
        throw std::runtime_error("failed to create UDP socket");
    }

    std::memset(&receiverAddr_, 0, sizeof(receiverAddr_));
    receiverAddr_.sin_family = AF_INET;
    receiverAddr_.sin_port = htons(port);

    if (inet_pton(AF_INET, ip.c_str(), &receiverAddr_.sin_addr) != 1) {
        close(sockFd_);
        throw std::runtime_error("invalid receiver IP address");
    }

    int sndBufSize = 4 * 1024 * 1024;
    setsockopt(sockFd_, SOL_SOCKET, SO_SNDBUF,
               &sndBufSize, sizeof(sndBufSize));
}

UdpSender::~UdpSender() {
    if (sockFd_ != -1) {
        close(sockFd_);
    }
}

int UdpSender::socketFd() const {
    return sockFd_;
}

const sockaddr_in* UdpSender::receiverAddr() const {
    return &receiverAddr_;
}

socklen_t UdpSender::receiverAddrLen() const {
    return sizeof(receiverAddr_);
}
#pragma once

#include <string>
#include <cstdint>

#include <sys/socket.h>
#include <netinet/in.h>

class UdpSender {
private:
    int sockFd_;
    sockaddr_in receiverAddr_;

public:
    UdpSender(const std::string& ip, uint16_t port);
    ~UdpSender();

    UdpSender(const UdpSender&) = delete;
    UdpSender& operator=(const UdpSender&) = delete;

    int socketFd() const;
    const sockaddr_in* receiverAddr() const;
    socklen_t receiverAddrLen() const;
};
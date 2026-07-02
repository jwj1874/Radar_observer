#include "StartSignalReceiver.hpp"

#include <array>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <utility>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

std::string trimAsciiWhitespace(const char* data, size_t length)
{
    const char* begin = data;
    const char* end = data + length;

    while (begin < end && (*begin == ' ' || *begin == '\t' ||
                           *begin == '\r' || *begin == '\n')) {
        ++begin;
    }

    while (end > begin && (*(end - 1) == ' ' || *(end - 1) == '\t' ||
                           *(end - 1) == '\r' || *(end - 1) == '\n')) {
        --end;
    }

    return std::string(begin, end);
}

} // namespace

StartSignalReceiver::StartSignalReceiver(uint16_t listenPort,
                                         std::string commandPrefix)
    : sockFd_(-1),
      listenPort_(listenPort),
      commandPrefix_(std::move(commandPrefix))
{
    sockFd_ = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockFd_ == -1) {
        throw std::runtime_error("failed to create start signal socket");
    }

    int reuse = 1;
    if (setsockopt(sockFd_, SOL_SOCKET, SO_REUSEADDR,
                   &reuse, sizeof(reuse)) == -1) {
        close(sockFd_);
        sockFd_ = -1;
        throw std::runtime_error("failed to set SO_REUSEADDR");
    }

    sockaddr_in listenAddr{};
    listenAddr.sin_family = AF_INET;
    listenAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    listenAddr.sin_port = htons(listenPort_);

    if (bind(sockFd_,
             reinterpret_cast<const sockaddr*>(&listenAddr),
             sizeof(listenAddr)) == -1) {
        const std::string err = std::strerror(errno);
        close(sockFd_);
        sockFd_ = -1;
        throw std::runtime_error("failed to bind start signal socket: " + err);
    }
}

StartSignalReceiver::~StartSignalReceiver()
{
    if (sockFd_ != -1) {
        close(sockFd_);
    }
}

int StartSignalReceiver::waitForIndex()
{
    std::array<char, 1024> buffer{};

    std::cout << "[INFO] waiting for UDP start signal on port "
              << listenPort_ << " (prefix: " << commandPrefix_ << "<N>)"
              << std::endl;

    while (true) {
        sockaddr_in senderAddr{};
        socklen_t senderLen = sizeof(senderAddr);

        const ssize_t received = recvfrom(
            sockFd_,
            buffer.data(),
            buffer.size(),
            0,
            reinterpret_cast<sockaddr*>(&senderAddr),
            &senderLen
        );

        if (received < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw std::runtime_error("failed to receive start signal");
        }

        const std::string command =
            trimAsciiWhitespace(buffer.data(), static_cast<size_t>(received));

        char senderIp[INET_ADDRSTRLEN] = {};
        inet_ntop(AF_INET, &senderAddr.sin_addr, senderIp, sizeof(senderIp));

        // 대소문자 무관하게 prefix 비교
        if (command.size() > commandPrefix_.size()) {
            std::string cmdLower = command;
            std::string prefixLower = commandPrefix_;
            for (auto& c : cmdLower)    c = static_cast<char>(std::tolower(c));
            for (auto& c : prefixLower) c = static_cast<char>(std::tolower(c));

            if (cmdLower.substr(0, prefixLower.size()) == prefixLower) {
                const std::string indexStr = command.substr(commandPrefix_.size());
                try {
                    int idx = std::stoi(indexStr);
                    std::cout << "[INFO] received start signal (index=" << idx
                              << ") from " << senderIp << ":"
                              << ntohs(senderAddr.sin_port) << "\n";
                    return idx;
                } catch (...) {
                    // 숫자가 아니면 무시
                }
            }
        }

        std::cerr << "[WARN] ignored UDP command from "
                  << senderIp << ":" << ntohs(senderAddr.sin_port)
                  << " ('" << command << "')\n";
    }
}

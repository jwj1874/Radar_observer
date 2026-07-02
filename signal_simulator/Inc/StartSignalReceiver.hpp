#pragma once

#include <cstdint>
#include <string>

class StartSignalReceiver {
private:
    int sockFd_;
    uint16_t listenPort_;
    std::string commandPrefix_;

public:
    explicit StartSignalReceiver(uint16_t listenPort,
                                 std::string commandPrefix = "START");
    ~StartSignalReceiver();

    StartSignalReceiver(const StartSignalReceiver&) = delete;
    StartSignalReceiver& operator=(const StartSignalReceiver&) = delete;

    // "start1" 같은 신호를 기다려 뒤의 숫자를 반환
    int waitForIndex();
};

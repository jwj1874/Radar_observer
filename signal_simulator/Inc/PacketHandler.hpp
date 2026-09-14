#pragma once

#include <vector>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "PacketHeader.hpp"

class PacketHandler {
private:
    size_t numDwell_;
    size_t DwellIQSize_;
    size_t DwellBlockSize_;

    std::vector<ICDHeader*> icdAddrs_;
    std::vector<float*> iqAddrs_;

public:
    explicit PacketHandler(void* base, size_t fileSize);
    ~PacketHandler();

    size_t getNumDwell();
    size_t getIQSize();

    ICDHeader* getICDHeader(size_t dwellIndex);
    float* getIQAddr(size_t dwellIndex);
};
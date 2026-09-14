#include "PacketHandler.hpp"

PacketHandler::PacketHandler(void* base, size_t fileSize)
{
    if (!base || fileSize == 0) {
        throw std::runtime_error("invalid input to PacketHandler");
    }

    uint8_t* byteBase = static_cast<uint8_t*>(base);

    // 첫 dwell 기준으로 구조 계산
    ICDHeader* firstHeader =
        reinterpret_cast<ICDHeader*>(byteBase);

    DwellIQSize_ =
        static_cast<size_t>(firstHeader->NumSample) *
        static_cast<size_t>(firstHeader->NumPulse) *
        2u *
        sizeof(float);

    DwellBlockSize_ = 232 + DwellIQSize_;

    if (DwellBlockSize_ == 0 || fileSize % DwellBlockSize_ != 0) {
        throw std::runtime_error("file size not aligned with dwell block");
    }

    numDwell_ = fileSize / DwellBlockSize_;

    for (size_t i = 0; i < numDwell_; i++) {
        uint8_t* dwellBase = byteBase + i * DwellBlockSize_;

        ICDHeader* icd = reinterpret_cast<ICDHeader*>(dwellBase);
        float* iq = reinterpret_cast<float*>(dwellBase + 232);

        icdAddrs_.push_back(icd);
        iqAddrs_.push_back(iq);
    }
}

PacketHandler::~PacketHandler()
{
    icdAddrs_.clear();
    iqAddrs_.clear();
}

size_t PacketHandler::getNumDwell()
{
    return numDwell_;
}

size_t PacketHandler::getIQSize()
{
    return DwellIQSize_;
}

ICDHeader* PacketHandler::getICDHeader(size_t dwellIndex)
{
    if (dwellIndex < numDwell_) {
        return icdAddrs_[dwellIndex];
    }
    return nullptr;
}

float* PacketHandler::getIQAddr(size_t dwellIndex)
{
    if (dwellIndex < numDwell_) {
        return iqAddrs_[dwellIndex];
    }
    return nullptr;
}
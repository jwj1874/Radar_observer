#pragma once

#include <complex>
#include <cstdint>
#include <span>

#include "radar/types.hpp"

namespace radar {

// abstraction over "however we get IQ data in" -- UDP today, could be a
// file reader later. Whatever owns this hands back a view into its own
// buffer, valid until the next call (same idea as the old rxsigs[] arrays).
class ISignalSource {
public:
    virtual ~ISignalSource() = default;

    // blocks until a full dwell has come in and been matched to a known
    // config. false = something went wrong on the wire.
    virtual bool receive_dwell(IcdHeader& icd,
                                RadarConfig& matched_config,
                                std::span<const std::complex<float>>& iq) = 0;
};

} // namespace radar

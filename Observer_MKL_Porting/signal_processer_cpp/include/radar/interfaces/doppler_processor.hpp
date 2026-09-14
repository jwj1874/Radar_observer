#pragma once

#include <complex>
#include <span>

#include "radar/types.hpp"

namespace radar {

// MTD: window each range bin's pulse train, Doppler FFT, fftshift. armpl_mtd.c equivalent.
class IDopplerProcessor {
public:
    virtual ~IDopplerProcessor() = default;

    virtual void process(std::span<const std::complex<float>> mti_out,
                          DopplerResult& result,
                          double& elapsed_seconds) = 0;
};

} // namespace radar

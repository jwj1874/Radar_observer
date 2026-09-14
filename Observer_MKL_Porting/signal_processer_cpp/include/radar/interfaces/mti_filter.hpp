#pragma once

#include <complex>
#include <span>

namespace radar {

// 1st or 2nd order pulse canceller, per range bin. Same as armpl_mti.c.
class IMtiFilter {
public:
    virtual ~IMtiFilter() = default;

    virtual void process(std::span<const std::complex<float>> x,
                          std::span<std::complex<float>> y,
                          double& elapsed_seconds) = 0;
};

} // namespace radar

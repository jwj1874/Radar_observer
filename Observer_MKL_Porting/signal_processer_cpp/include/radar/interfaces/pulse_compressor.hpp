#pragma once

#include <complex>
#include <span>

namespace radar {

// pulse compression: convolve fast-time IQ against the matched filter,
// transpose to [range x pulse]. Same math as pc_loop in armpl_pc.c.
class IPulseCompressor {
public:
    virtual ~IPulseCompressor() = default;

    // x is [num_pulses x fast_time] row-major, y comes back [out_fast_time x
    // num_pulses] row-major (already transposed)
    virtual void process(std::span<const std::complex<float>> x,
                          std::span<std::complex<float>> y,
                          double& elapsed_seconds) = 0;

    virtual int fast_time() const = 0;
    virtual int num_pulses() const = 0;
    virtual int out_fast_time() const = 0; // fast_time - (num_pulse_samples - 1)
};

} // namespace radar

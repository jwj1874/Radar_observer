#pragma once

#include <complex>
#include <span>
#include <vector>

#include "radar/interfaces/pulse_compressor.hpp"
#include "radar/mkl/aligned_buffer.hpp"
#include "radar/mkl/fft_plan.hpp"
#include "radar/types.hpp"

namespace radar::mkl {

// fast-convolution pulse compression against a Taylor-windowed LFM matched
// filter, then transpose to [range x pulse]. Direct port of armpl_pc.c's
// math. The old code needed two FFTW plans per thread (forward + inverse);
// DFTI does both off one committed descriptor so that collapses to a
// single FftPlan per thread. ccopy_/comatcopy -> cblas_ccopy/mkl_comatcopy.
class MklPulseCompressor final : public IPulseCompressor {
public:
    explicit MklPulseCompressor(const RadarConfig& cfg);

    void process(std::span<const std::complex<float>> x,
                 std::span<std::complex<float>> y,
                 double& elapsed_seconds) override;

    int fast_time() const override;
    int num_pulses() const override;
    int out_fast_time() const override;

private:
    struct ThreadWorkspace {
        AlignedBuffer<std::complex<float>> x_pad; // zero-padded input / inverse-FFT output
        AlignedBuffer<std::complex<float>> X;     // forward FFT of x_pad
        AlignedBuffer<std::complex<float>> Y;     // X .* H, inverse-FFT input
        FftPlan plan;                             // shared for forward(x_pad->X), backward(Y->x_pad)

        ThreadWorkspace(int nfft_conv, bool in_place);
    };

    int fast_time_ = 0;
    int num_pulses_ = 0;
    int num_pulse_samples_ = 0;
    int out_fast_time_ = 0;
    int nfft_conv_ = 0;

    AlignedBuffer<std::complex<float>> h_freq_; // H = FFT(zero-padded matched filter)
    std::vector<ThreadWorkspace> workspaces_;   // one per OpenMP thread
    std::vector<std::complex<float>> pulse_range_; // [num_pulses x out_fast_time], pre-transpose
};

} // namespace radar::mkl

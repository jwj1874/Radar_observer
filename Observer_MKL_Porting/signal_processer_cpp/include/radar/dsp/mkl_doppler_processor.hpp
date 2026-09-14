#pragma once

#include <complex>
#include <vector>

#include "radar/interfaces/doppler_processor.hpp"
#include "radar/mkl/aligned_buffer.hpp"
#include "radar/mkl/fft_plan.hpp"
#include "radar/types.hpp"

namespace radar::mkl {

// MTD stage, same as armpl_mtd.c: Hamming window per range bin, Doppler
// FFT, fftshift. One FftPlan per thread instead of a raw fftwf_plan.
class MklDopplerProcessor final : public IDopplerProcessor {
public:
    // range_bins comes from the caller instead of cfg.num_fasttime_samples
    // on purpose -- it needs to match what the pulse compressor actually
    // wrote (out_fast_time()), see the comment on RadarPipeline for why.
    MklDopplerProcessor(int range_bins, const RadarConfig& cfg);

    void process(std::span<const std::complex<float>> mti_out,
                 DopplerResult& result,
                 double& elapsed_seconds) override;

private:
    struct ThreadWorkspace {
        AlignedBuffer<std::complex<float>> in;
        AlignedBuffer<std::complex<float>> out;
        FftPlan plan;

        ThreadWorkspace(int nfft, bool in_place);
    };

    int range_bins_ = 0;
    int num_pulses_ = 0;
    int nfft_ = 0;
    float prf_ = 0.0f;
    float fc_ = 0.0f;
    float c_ = 0.0f;

    std::vector<float> window_;
    std::vector<float> fd_axis_;
    std::vector<float> vel_axis_;
    std::vector<ThreadWorkspace> workspaces_;
};

} // namespace radar::mkl

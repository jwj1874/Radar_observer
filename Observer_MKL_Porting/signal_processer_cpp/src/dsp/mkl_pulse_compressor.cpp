#include "radar/dsp/mkl_pulse_compressor.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <vector>

#include <mkl.h>
#include <omp.h>

#include "radar/dsp/pc_math.hpp"

namespace radar::mkl {

MklPulseCompressor::ThreadWorkspace::ThreadWorkspace(int nfft_conv, bool in_place)
    : x_pad(static_cast<std::size_t>(nfft_conv)),
      X(static_cast<std::size_t>(nfft_conv)),
      Y(static_cast<std::size_t>(nfft_conv)),
      plan(nfft_conv, in_place)
{
}

MklPulseCompressor::MklPulseCompressor(const RadarConfig& cfg)
    : fast_time_(cfg.num_fasttime_samples), num_pulses_(cfg.num_pulses)
{
    num_pulse_samples_ = radar::dsp::pc_num_pulse_samples(cfg.fs_hz, cfg.pulsewidth_s);
    if (num_pulse_samples_ <= 0) {
        throw std::runtime_error("MklPulseCompressor: invalid pulse sample count");
    }

    std::vector<std::complex<float>> wav(static_cast<std::size_t>(num_pulse_samples_));
    std::vector<std::complex<float>> h(static_cast<std::size_t>(num_pulse_samples_));

    if (radar::dsp::build_lfm_reference(cfg, wav) < 0) {
        throw std::runtime_error("MklPulseCompressor: build_lfm_reference failed");
    }
    // window on, nbar=30, sll=30dB -- same defaults armpl_pc_create() used
    if (radar::dsp::build_matched_filter(true, 30, 30.0f, wav, h) < 0) {
        throw std::runtime_error("MklPulseCompressor: build_matched_filter failed");
    }

    const int conv_len = fast_time_ + num_pulse_samples_ - 1;
    nfft_conv_ = radar::dsp::next_pow2(conv_len);
    out_fast_time_ = fast_time_ - (num_pulse_samples_ - 1);
    if (out_fast_time_ <= 0) {
        throw std::runtime_error("MklPulseCompressor: fast_time too small for pulse length");
    }

    const int num_threads = omp_get_max_threads();
    workspaces_.reserve(static_cast<std::size_t>(num_threads));
    for (int t = 0; t < num_threads; ++t) {
        workspaces_.emplace_back(nfft_conv_, /*in_place=*/false);
    }

    // H = FFT(zero-padded matched filter)
    AlignedBuffer<std::complex<float>> h_pad(static_cast<std::size_t>(nfft_conv_));
    std::fill(h_pad.data(), h_pad.data() + h_pad.size(), std::complex<float>(0.0f, 0.0f));
    std::copy(h.begin(), h.end(), h_pad.data());

    h_freq_ = AlignedBuffer<std::complex<float>>(static_cast<std::size_t>(nfft_conv_));
    FftPlan h_plan(nfft_conv_, /*in_place=*/false);
    h_plan.forward(h_pad.data(), h_freq_.data());

    pulse_range_.resize(static_cast<std::size_t>(num_pulses_) * static_cast<std::size_t>(out_fast_time_));
}

void MklPulseCompressor::process(std::span<const std::complex<float>> x,
                                  std::span<std::complex<float>> y,
                                  double& elapsed_seconds)
{
    const auto start = std::chrono::steady_clock::now();

    const float scale = 1.0f / static_cast<float>(nfft_conv_);
    const int fasttime_tail = nfft_conv_ - fast_time_;

    #pragma omp parallel for schedule(static)
    for (int p = 0; p < num_pulses_; ++p) {
        const int tid = omp_get_thread_num();
        ThreadWorkspace& ws = workspaces_[static_cast<std::size_t>(tid)];

        std::copy_n(x.data() + static_cast<std::size_t>(p) * static_cast<std::size_t>(fast_time_),
                    static_cast<std::size_t>(fast_time_), ws.x_pad.data());
        std::fill_n(ws.x_pad.data() + fast_time_, fasttime_tail, std::complex<float>(0.0f, 0.0f));

        ws.plan.forward(ws.x_pad.data(), ws.X.data());

        for (int k = 0; k < nfft_conv_; ++k) {
            ws.Y[static_cast<std::size_t>(k)] =
                ws.X[static_cast<std::size_t>(k)] * h_freq_[static_cast<std::size_t>(k)];
        }

        ws.plan.backward(ws.Y.data(), ws.x_pad.data());

        for (int k = num_pulse_samples_ - 1; k < fast_time_; ++k) {
            const int dst_k = k - (num_pulse_samples_ - 1);
            pulse_range_[static_cast<std::size_t>(p) * static_cast<std::size_t>(out_fast_time_) +
                         static_cast<std::size_t>(dst_k)] = ws.x_pad[static_cast<std::size_t>(k)] * scale;
        }
    }

    // transpose [num_pulses x out_fast_time] -> [out_fast_time x num_pulses].
    // same call signature as ArmPL's comatcopy(), makes sense since ArmPL
    // copied this function from MKL in the first place.
    const MKL_Complex8 alpha{1.0f, 0.0f};
    mkl_comatcopy('R', 'T',
                  static_cast<std::size_t>(num_pulses_),
                  static_cast<std::size_t>(out_fast_time_),
                  alpha,
                  reinterpret_cast<const MKL_Complex8*>(pulse_range_.data()),
                  static_cast<std::size_t>(out_fast_time_),
                  reinterpret_cast<MKL_Complex8*>(y.data()),
                  static_cast<std::size_t>(num_pulses_));

    elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

int MklPulseCompressor::fast_time() const
{
    return fast_time_;
}

int MklPulseCompressor::num_pulses() const
{
    return num_pulses_;
}

int MklPulseCompressor::out_fast_time() const
{
    return out_fast_time_;
}

} // namespace radar::mkl

#include "radar/dsp/mkl_doppler_processor.hpp"

#include <chrono>
#include <stdexcept>

#include <omp.h>

#include "radar/dsp/mtd_math.hpp"

namespace radar::mkl {

MklDopplerProcessor::ThreadWorkspace::ThreadWorkspace(int nfft, bool in_place)
    : in(static_cast<std::size_t>(nfft)),
      out(static_cast<std::size_t>(nfft)),
      plan(nfft, in_place)
{
}

MklDopplerProcessor::MklDopplerProcessor(int range_bins, const RadarConfig& cfg)
    : range_bins_(range_bins),
      num_pulses_(cfg.num_pulses),
      nfft_(cfg.num_pulses), // no Doppler zero-padding, matches armpl_mtd.c
      prf_(cfg.prf_hz),
      fc_(cfg.fc_hz),
      c_(cfg.c_mps)
{
    if (radar::dsp::mtd_validate_input(range_bins_, num_pulses_, nfft_, prf_, fc_, c_) < 0) {
        throw std::runtime_error("MklDopplerProcessor: invalid config");
    }

    window_.resize(static_cast<std::size_t>(num_pulses_));
    radar::dsp::build_hamming_window(window_);

    const int num_threads = omp_get_max_threads();
    workspaces_.reserve(static_cast<std::size_t>(num_threads));
    for (int t = 0; t < num_threads; ++t) {
        workspaces_.emplace_back(nfft_, /*in_place=*/false);
    }

    fd_axis_.resize(static_cast<std::size_t>(nfft_));
    vel_axis_.resize(static_cast<std::size_t>(nfft_));
    const float lambda = c_ / fc_;
    for (int k = 0; k < nfft_; ++k) {
        const float fd = (static_cast<float>(k) - static_cast<float>(nfft_ / 2)) * (prf_ / static_cast<float>(nfft_));
        fd_axis_[static_cast<std::size_t>(k)] = fd; 
        vel_axis_[static_cast<std::size_t>(k)] = fd * lambda / 2.0f;
    }
}

void MklDopplerProcessor::process(std::span<const std::complex<float>> mti_out,
                                   DopplerResult& result,
                                   double& elapsed_seconds)
{
    const auto start = std::chrono::steady_clock::now();

    const std::size_t total = static_cast<std::size_t>(range_bins_) * static_cast<std::size_t>(nfft_);
    if (result.doppler_map.size() != total) {
        result.doppler_map.resize(total);
    }
    result.range_bins = range_bins_;
    result.nfft = nfft_;
    if (result.fd_axis.size() != fd_axis_.size()) {
        result.fd_axis = fd_axis_;
    }
    if (result.vel_axis.size() != vel_axis_.size()) {
        result.vel_axis = vel_axis_;
    }

    const int half = nfft_ / 2;

    #pragma omp parallel for schedule(static)
    for (int r = 0; r < range_bins_; ++r) {
        const int tid = omp_get_thread_num();
        ThreadWorkspace& ws = workspaces_[static_cast<std::size_t>(tid)];

        const std::complex<float>* src_row = mti_out.data() + static_cast<std::size_t>(r) * static_cast<std::size_t>(nfft_);
        for (int k = 0; k < nfft_; ++k) {
            ws.in[static_cast<std::size_t>(k)] = src_row[k] * window_[static_cast<std::size_t>(k)];
        }

        ws.plan.forward(ws.in.data(), ws.out.data());

        std::complex<float>* dst_row = result.doppler_map.data() + static_cast<std::size_t>(r) * static_cast<std::size_t>(nfft_);
        for (int k = 0; k < half; ++k) {
            dst_row[k] = ws.out[static_cast<std::size_t>(k + half)];
            dst_row[k + half] = ws.out[static_cast<std::size_t>(k)];
        }
    }

    elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

} // namespace radar::mkl

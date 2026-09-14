#include "radar/dsp/naive_cfar_detector.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace radar::dsp {

NaiveCfarDetector::NaiveCfarDetector(int num_range_bins, int num_doppler_bins,
                                      int train_r, int train_d, int guard_r, int guard_d, float pfa)
    : num_range_bins_(num_range_bins),
      num_doppler_bins_(num_doppler_bins),
      num_train_r_(train_r),
      num_train_d_(train_d),
      num_guard_r_(guard_r),
      num_guard_d_(guard_d)
{
    if (pfa <= 0.0f || pfa >= 1.0f) {
        throw std::runtime_error("NaiveCfarDetector: pfa must be in (0, 1)");
    }
    if (num_range_bins_ <= 0 || num_doppler_bins_ <= 0) {
        throw std::runtime_error("NaiveCfarDetector: invalid map dimensions");
    }
    if (num_train_r_ < 0 || num_train_d_ < 0 || num_guard_r_ < 0 || num_guard_d_ < 0) {
        throw std::runtime_error("NaiveCfarDetector: negative window size");
    }

    win_r_ = num_train_r_ + num_guard_r_;
    win_d_ = num_train_d_ + num_guard_d_;
    if (num_range_bins_ <= 2 * win_r_ || num_doppler_bins_ <= 2 * win_d_) {
        throw std::runtime_error("NaiveCfarDetector: map too small for the requested window");
    }

    const int outer_cells = (2 * win_r_ + 1) * (2 * win_d_ + 1);
    const int guard_cells = (2 * num_guard_r_ + 1) * (2 * num_guard_d_ + 1);
    const int training_count = outer_cells - guard_cells;
    if (training_count <= 0) {
        throw std::runtime_error("NaiveCfarDetector: guard window swallows the training window");
    }

    const float scale = static_cast<float>(training_count) *
                         (std::pow(pfa, -1.0f / static_cast<float>(training_count)) - 1.0f);
    final_scale_ = scale / static_cast<float>(training_count);

    col_sum_outer_.resize(static_cast<std::size_t>(num_doppler_bins_));
    col_sum_guard_.resize(static_cast<std::size_t>(num_doppler_bins_));
}

void NaiveCfarDetector::process(const DopplerResult& doppler,
                                 std::span<float> power_map,
                                 std::span<float> threshold_map,
                                 std::span<int> det_mask,
                                 double& elapsed_seconds)
{
    const auto start = std::chrono::steady_clock::now();

    const int R = num_range_bins_;
    const int D = num_doppler_bins_;

    for (int r = 0; r < R; ++r) {
        for (int d = 0; d < D; ++d) {
            const std::complex<float> v = doppler.doppler_map[static_cast<std::size_t>(r) * D + d];
            power_map[static_cast<std::size_t>(r) * D + d] = std::norm(v);
        }
    }

    int or1 = 0, or2 = 2 * win_r_;
    int gr1 = win_r_ - num_guard_r_, gr2 = win_r_ + num_guard_r_;

    for (int d = 0; d < D; ++d) {
        float sum_o = 0.0f, sum_g = 0.0f;
        for (int rr = or1; rr <= or2; ++rr) {
            sum_o += power_map[static_cast<std::size_t>(rr) * D + d];
        }
        for (int rr = gr1; rr <= gr2; ++rr) {
            sum_g += power_map[static_cast<std::size_t>(rr) * D + d];
        }
        col_sum_outer_[static_cast<std::size_t>(d)] = sum_o;
        col_sum_guard_[static_cast<std::size_t>(d)] = sum_g;
    }

    for (int r = win_r_; r < R - win_r_; ++r) {
        if (r > win_r_) {
            or1 = r - win_r_;
            or2 = r + win_r_;
            gr1 = r - num_guard_r_;
            gr2 = r + num_guard_r_;
            for (int d = 0; d < D; ++d) {
                col_sum_outer_[static_cast<std::size_t>(d)] +=
                    power_map[static_cast<std::size_t>(or2) * D + d] -
                    power_map[static_cast<std::size_t>(or1 - 1) * D + d];
                col_sum_guard_[static_cast<std::size_t>(d)] +=
                    power_map[static_cast<std::size_t>(gr2) * D + d] -
                    power_map[static_cast<std::size_t>(gr1 - 1) * D + d];
            }
        }

        float noise_outer = 0.0f, noise_guard = 0.0f;
        for (int d = 0; d <= 2 * win_d_; ++d) {
            noise_outer += col_sum_outer_[static_cast<std::size_t>(d)];
        }
        for (int d = win_d_ - num_guard_d_; d <= win_d_ + num_guard_d_; ++d) {
            noise_guard += col_sum_guard_[static_cast<std::size_t>(d)];
        }

        for (int d = win_d_; d < D - win_d_; ++d) {
            const float noise_sum = noise_outer - noise_guard;
            const std::size_t idx = static_cast<std::size_t>(r) * D + d;

            threshold_map[idx] = std::max(0.0f, final_scale_ * noise_sum);
            det_mask[idx] = (power_map[idx] > threshold_map[idx]) ? 1 : 0;

            noise_outer += col_sum_outer_[static_cast<std::size_t>(d + win_d_ + 1)] -
                            col_sum_outer_[static_cast<std::size_t>(d - win_d_)];
            noise_guard += col_sum_guard_[static_cast<std::size_t>(d + num_guard_d_ + 1)] -
                            col_sum_guard_[static_cast<std::size_t>(d - num_guard_d_)];
        }
    }

    elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

int NaiveCfarDetector::num_range_bins() const
{
    return num_range_bins_;
}

int NaiveCfarDetector::num_doppler_bins() const
{
    return num_doppler_bins_;
}

} // namespace radar::dsp

#pragma once

#include <vector>

#include "radar/interfaces/cfar_detector.hpp"

namespace radar::dsp {

// CA-CFAR over a sliding range/doppler window, using running column sums
// so the whole map is one O(range*doppler) pass instead of recomputing the
// window sum at every cell. Ported straight from armpl_cfar.c -- it never
// touched ArmPL to begin with, so nothing MKL-specific needed here.
class NaiveCfarDetector final : public ICfarDetector {
public:
    NaiveCfarDetector(int num_range_bins, int num_doppler_bins,
                       int train_r, int train_d, int guard_r, int guard_d, float pfa);

    void process(const DopplerResult& doppler,
                 std::span<float> power_map,
                 std::span<float> threshold_map,
                 std::span<int> det_mask,
                 double& elapsed_seconds) override;

    int num_range_bins() const override;
    int num_doppler_bins() const override;

private:
    int num_range_bins_;
    int num_doppler_bins_;
    int num_train_r_;
    int num_train_d_;
    int num_guard_r_;
    int num_guard_d_;
    int win_r_;         // num_train_r_ + num_guard_r_
    int win_d_;          // num_train_d_ + num_guard_d_
    float final_scale_; // pfa-derived threshold scale / training cell count, precomputed once

    std::vector<float> col_sum_outer_;
    std::vector<float> col_sum_guard_;
};

} // namespace radar::dsp

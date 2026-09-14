#include "radar/dsp/naive_clusterer.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>

namespace radar::dsp {

namespace {

float range_from_bin(int r_idx, float fs, float c)
{
    return static_cast<float>(r_idx) * c / (2.0f * fs);
}

} // namespace

NaiveClusterer::NaiveClusterer(int num_range_bins, int num_doppler_bins, int range_radius,
                                int doppler_radius, float fs_hz, float c_mps)
    : num_range_bins_(num_range_bins),
      num_doppler_bins_(num_doppler_bins),
      range_radius_(range_radius),
      doppler_radius_(doppler_radius),
      fs_hz_(fs_hz),
      c_mps_(c_mps)
{
    if (num_range_bins_ <= 0 || num_doppler_bins_ <= 0) {
        throw std::runtime_error("NaiveClusterer: invalid map dimensions");
    }

    const std::size_t total =
        static_cast<std::size_t>(num_range_bins_) * static_cast<std::size_t>(num_doppler_bins_);
    visited_.resize(total);
    queue_.resize(total);
}

std::vector<Detection> NaiveClusterer::process(std::span<const int> det_mask,
                                                std::span<const float> power_map,
                                                const DopplerResult& doppler,
                                                int max_targets,
                                                double& elapsed_seconds)
{
    const auto start = std::chrono::steady_clock::now();

    std::vector<Detection> peaks;
    if (max_targets <= 0) {
        elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        return peaks;
    }

    const int R = num_range_bins_;
    const int D = num_doppler_bins_;

    std::fill(visited_.begin(), visited_.end(), 0);

    for (int r = 0; r < R; ++r) {
        for (int d = 0; d < D; ++d) {
            const std::size_t idx = static_cast<std::size_t>(r) * D + d;
            if (!det_mask[idx] || visited_[idx]) {
                continue;
            }

            int front = 0, rear = 0;
            int peak_r = r, peak_d = d;
            float peak_power = power_map[idx];

            visited_[idx] = 1;
            queue_[static_cast<std::size_t>(rear++)] = {r, d};

            while (front < rear) {
                const auto [cur_r, cur_d] = queue_[static_cast<std::size_t>(front++)];
                const std::size_t cur_idx = static_cast<std::size_t>(cur_r) * D + cur_d;
                const float cur_power = power_map[cur_idx];

                if (cur_power > peak_power) {
                    peak_power = cur_power;
                    peak_r = cur_r;
                    peak_d = cur_d;
                }

                for (int dr = -range_radius_; dr <= range_radius_; ++dr) {
                    for (int dd = -doppler_radius_; dd <= doppler_radius_; ++dd) {
                        if (dr == 0 && dd == 0) {
                            continue;
                        }
                        const int nr = cur_r + dr;
                        const int nd = cur_d + dd;
                        if (nr < 0 || nr >= R || nd < 0 || nd >= D) {
                            continue;
                        }
                        const std::size_t nidx = static_cast<std::size_t>(nr) * D + nd;
                        if (!det_mask[nidx] || visited_[nidx]) {
                            continue;
                        }
                        visited_[nidx] = 1;
                        queue_[static_cast<std::size_t>(rear++)] = {nr, nd};
                    }
                }
            }

            Detection det;
            det.range_bin = peak_r;
            det.doppler_bin = peak_d;
            det.peak_power = peak_power;
            peaks.push_back(det);
        }
    }

    std::sort(peaks.begin(), peaks.end(),
              [](const Detection& a, const Detection& b) { return a.peak_power > b.peak_power; });

    if (static_cast<int>(peaks.size()) > max_targets) {
        peaks.resize(static_cast<std::size_t>(max_targets));
    }

    for (Detection& det : peaks) {
        det.distance_m = range_from_bin(det.range_bin, fs_hz_, c_mps_);
        det.speed_mps = doppler.vel_axis[static_cast<std::size_t>(det.doppler_bin)];
    }

    elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return peaks;
}

} // namespace radar::dsp

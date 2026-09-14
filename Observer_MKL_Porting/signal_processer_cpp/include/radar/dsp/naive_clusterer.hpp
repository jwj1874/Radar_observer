#pragma once

#include <cstdint>
#include <vector>

#include "radar/interfaces/clusterer.hpp"

namespace radar::dsp {

// flood-fills connected CFAR hits (neighborhood is +/-range_radius x
// +/-doppler_radius) into blobs, keeps each blob's peak cell, sorts by
// power descending. Same as armpl_cluster.c -- another one that never
// depended on ArmPL, so it's a plain port.
class NaiveClusterer final : public IClusterer {
public:
    NaiveClusterer(int num_range_bins, int num_doppler_bins, int range_radius, int doppler_radius,
                    float fs_hz, float c_mps);

    std::vector<Detection> process(std::span<const int> det_mask,
                                    std::span<const float> power_map,
                                    const DopplerResult& doppler,
                                    int max_targets,
                                    double& elapsed_seconds) override;

private:
    int num_range_bins_;
    int num_doppler_bins_;
    int range_radius_;
    int doppler_radius_;
    float fs_hz_;
    float c_mps_;

    // Scratch reused across calls to avoid per-dwell heap churn.
    std::vector<std::uint8_t> visited_;
    std::vector<std::pair<int, int>> queue_;
};

} // namespace radar::dsp

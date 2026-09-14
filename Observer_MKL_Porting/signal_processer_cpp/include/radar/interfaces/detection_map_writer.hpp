#pragma once

#include <span>
#include <vector>

#include "radar/types.hpp"

namespace radar {

// this one's new -- no GUI to send results to anymore, so instead of the old
// Udp/TCP senders this just dumps the CFAR + cluster output for a dwell to
// disk: the range/doppler power map plus the final detection list.
class IDetectionMapWriter {
public:
    virtual ~IDetectionMapWriter() = default;

    virtual void write_dwell(std::uint32_t dwell_id,
                              const RadarConfig& config,
                              const DwellTiming& timing,
                              int range_bins,
                              int doppler_bins,
                              std::span<const float> power_map,
                              std::span<const float> threshold_map,
                              std::span<const int> det_mask,
                              const std::vector<Detection>& detections) = 0;
};

} // namespace radar

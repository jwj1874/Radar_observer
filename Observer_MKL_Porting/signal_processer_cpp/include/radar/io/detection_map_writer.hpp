#pragma once

#include <filesystem>
#include <string>

#include "radar/interfaces/detection_map_writer.hpp"

namespace radar::io {

// no GUI on the other end anymore, so instead of the old Udp/SendGraphData
// network senders this just writes each dwell's CFAR map + detections to
// <output_dir>/dwell_<id>/:
//
//   meta.txt              -- dwell id, config, per-stage timings
//   range_doppler_map.bin -- int32 header (range_bins, doppler_bins) then
//                             power_map[float], threshold_map[float],
//                             det_mask[int32], each range*doppler elements
//   detections.csv        -- one row per clustered target: range_bin,
//                             doppler_bin, distance_m, speed_mps, peak_power
class DetectionMapWriter final : public IDetectionMapWriter {
public:
    explicit DetectionMapWriter(std::filesystem::path output_dir);

    void write_dwell(std::uint32_t dwell_id,
                      const RadarConfig& config,
                      const DwellTiming& timing,
                      int range_bins,
                      int doppler_bins,
                      std::span<const float> power_map,
                      std::span<const float> threshold_map,
                      std::span<const int> det_mask,
                      const std::vector<Detection>& detections) override;

private:
    std::filesystem::path output_dir_;
};

} // namespace radar::io

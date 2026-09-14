#pragma once

#include <memory>
#include <vector>

#include "radar/interfaces/cfar_detector.hpp"
#include "radar/interfaces/clusterer.hpp"
#include "radar/interfaces/detection_map_writer.hpp"
#include "radar/interfaces/doppler_processor.hpp"
#include "radar/interfaces/mti_filter.hpp"
#include "radar/interfaces/pulse_compressor.hpp"
#include "radar/interfaces/signal_source.hpp"
#include "radar/types.hpp"

namespace radar {

// Runs one dwell start to finish: SignalIO -> PC -> MTI -> MTD -> CFAR ->
// Cluster -> DetectionMapWriter. Same order as the old radar_loop() in
// radar.c. Like the original, we keep one Instance (a full PC/MTI/MTD/CFAR/
// Cluster set) per config loaded from the CSV, and pick whichever one
// matches the dwell that just came in.
//
// One thing I changed on purpose: MTI/MTD/CFAR/Cluster here all use
// IPulseCompressor::out_fast_time() as the range bin count, not the raw
// cfg.num_fasttime_samples the ArmPL code used. Turns out the old code's
// rxsig_pc buffer was allocated at num_fasttime_samples rows but PC only
// ever fills out_fast_time of them -- the rest was just whatever garbage
// was sitting in memory, and it was flowing straight into MTI/MTD/CFAR.
// Using out_fast_time everywhere fixes that.
class RadarPipeline {
public:
    RadarPipeline(std::unique_ptr<ISignalSource> source,
                  std::vector<RadarConfig> configs,
                  std::unique_ptr<IDetectionMapWriter> writer,
                  int max_targets = 30);

    // blocks until one dwell has been received and processed. false means
    // I/O error or the ICD header didn't match any config we know about.
    // Pass out_dwell_id/out_timing if you want the dwell id + per-stage
    // timings back (main.cpp uses these for the console timing log).
    bool run_one_dwell(std::uint32_t* out_dwell_id = nullptr, DwellTiming* out_timing = nullptr);

private:
    struct Instance {
        RadarConfig config;
        std::unique_ptr<IPulseCompressor> pc;
        std::unique_ptr<IMtiFilter> mti;
        std::unique_ptr<IDopplerProcessor> mtd;
        std::unique_ptr<ICfarDetector> cfar;
        std::unique_ptr<IClusterer> cluster;

        std::vector<std::complex<float>> pc_out;
        std::vector<std::complex<float>> mti_out;
        DopplerResult doppler;
        std::vector<float> power_map;
        std::vector<float> threshold_map;
        std::vector<int> det_mask;
    };

    int find_instance(const RadarConfig& matched) const;

    std::unique_ptr<ISignalSource> source_;
    std::vector<Instance> instances_;
    std::unique_ptr<IDetectionMapWriter> writer_;
    int max_targets_;
};

} // namespace radar

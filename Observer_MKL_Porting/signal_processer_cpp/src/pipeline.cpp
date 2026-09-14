#include "radar/pipeline.hpp"

#include "radar/dsp/mkl_doppler_processor.hpp"
#include "radar/dsp/mkl_mti_filter.hpp"
#include "radar/dsp/mkl_pulse_compressor.hpp"
#include "radar/dsp/naive_cfar_detector.hpp"
#include "radar/dsp/naive_clusterer.hpp"

namespace radar {

namespace {

// same fields armpl_signal_io.c compared to match an ICD header to a config
bool configs_equal(const RadarConfig& a, const RadarConfig& b)
{
    return a.num_pulses == b.num_pulses && a.num_fasttime_samples == b.num_fasttime_samples &&
           a.fc_hz == b.fc_hz && a.fs_hz == b.fs_hz && a.prf_hz == b.prf_hz &&
           a.pulsewidth_s == b.pulsewidth_s && a.sweepbandwidth_hz == b.sweepbandwidth_hz;
}

// same CFAR/cluster params radar_create() used to call cfar_create(..., 16,
// 8, 4, 2, 1e-11, ...) and cluster_create(..., 2, 2) with -- kept them as-is
constexpr int kCfarTrainRange = 16;
constexpr int kCfarTrainDoppler = 8;
constexpr int kCfarGuardRange = 4;
constexpr int kCfarGuardDoppler = 2;
constexpr float kCfarPfa = 1e-11f;
constexpr int kClusterRangeRadius = 2;
constexpr int kClusterDopplerRadius = 2;

} // namespace

RadarPipeline::RadarPipeline(std::unique_ptr<ISignalSource> source,
                              std::vector<RadarConfig> configs,
                              std::unique_ptr<IDetectionMapWriter> writer,
                              int max_targets)
    : source_(std::move(source)), writer_(std::move(writer)), max_targets_(max_targets)
{
    instances_.reserve(configs.size());
    for (const RadarConfig& cfg : configs) {
        Instance inst;
        inst.config = cfg;
        inst.pc = std::make_unique<mkl::MklPulseCompressor>(cfg);

        const int range_bins = inst.pc->out_fast_time();
        const int doppler_bins = cfg.num_pulses;

        inst.mti = std::make_unique<mkl::MklMtiFilter>(range_bins, cfg.num_pulses, /*order=*/1);
        inst.mtd = std::make_unique<mkl::MklDopplerProcessor>(range_bins, cfg);
        inst.cfar = std::make_unique<dsp::NaiveCfarDetector>(range_bins, doppler_bins, kCfarTrainRange,
                                                               kCfarTrainDoppler, kCfarGuardRange,
                                                               kCfarGuardDoppler, kCfarPfa);
        inst.cluster = std::make_unique<dsp::NaiveClusterer>(range_bins, doppler_bins, kClusterRangeRadius,
                                                                kClusterDopplerRadius, cfg.fs_hz, cfg.c_mps);

        const std::size_t plane = static_cast<std::size_t>(range_bins) * static_cast<std::size_t>(doppler_bins);
        inst.pc_out.resize(plane);
        inst.mti_out.assign(plane, std::complex<float>(0.0f, 0.0f));
        inst.power_map.resize(plane);
        inst.threshold_map.resize(plane);
        inst.det_mask.resize(plane);

        instances_.push_back(std::move(inst));
    }
}

int RadarPipeline::find_instance(const RadarConfig& matched) const
{
    for (std::size_t i = 0; i < instances_.size(); ++i) {
        if (configs_equal(instances_[i].config, matched)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool RadarPipeline::run_one_dwell(std::uint32_t* out_dwell_id, DwellTiming* out_timing)
{
    IcdHeader icd;
    RadarConfig matched;
    std::span<const std::complex<float>> iq;

    if (!source_->receive_dwell(icd, matched, iq)) {
        return false;
    }

    const int idx = find_instance(matched);
    if (idx < 0) {
        return false;
    }
    Instance& inst = instances_[static_cast<std::size_t>(idx)];

    DwellTiming timing;
    inst.pc->process(iq, inst.pc_out, timing.pc_s);
    inst.mti->process(inst.pc_out, inst.mti_out, timing.mti_s);
    inst.mtd->process(inst.mti_out, inst.doppler, timing.mtd_s);
    inst.cfar->process(inst.doppler, inst.power_map, inst.threshold_map, inst.det_mask, timing.cfar_s);
    std::vector<Detection> detections =
        inst.cluster->process(inst.det_mask, inst.power_map, inst.doppler, max_targets_, timing.cluster_s);

    writer_->write_dwell(icd.dwell_id, inst.config, timing, inst.cfar->num_range_bins(),
                          inst.cfar->num_doppler_bins(), inst.power_map, inst.threshold_map,
                          inst.det_mask, detections);

    if (out_dwell_id) {
        *out_dwell_id = icd.dwell_id;
    }
    if (out_timing) {
        *out_timing = timing;
    }
    return true;
}

} // namespace radar

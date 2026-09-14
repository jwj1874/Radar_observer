#include "radar/io/detection_map_writer.hpp"

#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace radar::io {

DetectionMapWriter::DetectionMapWriter(std::filesystem::path output_dir)
    : output_dir_(std::move(output_dir))
{
    std::filesystem::create_directories(output_dir_);
}

void DetectionMapWriter::write_dwell(std::uint32_t dwell_id,
                                      const RadarConfig& config,
                                      const DwellTiming& timing,
                                      int range_bins,
                                      int doppler_bins,
                                      std::span<const float> power_map,
                                      std::span<const float> threshold_map,
                                      std::span<const int> det_mask,
                                      const std::vector<Detection>& detections)
{
    std::ostringstream dir_name;
    dir_name << "dwell_" << std::setw(6) << std::setfill('0') << dwell_id;
    const std::filesystem::path dwell_dir = output_dir_ / dir_name.str();
    std::filesystem::create_directories(dwell_dir);

    // meta.txt
    {
        std::ofstream meta(dwell_dir / "meta.txt");
        if (!meta) {
            throw std::runtime_error("DetectionMapWriter: cannot open meta.txt in " + dwell_dir.string());
        }
        meta << "dwell_id=" << dwell_id << '\n'
             << "range_bins=" << range_bins << '\n'
             << "doppler_bins=" << doppler_bins << '\n'
             << "fc_hz=" << config.fc_hz << '\n'
             << "fs_hz=" << config.fs_hz << '\n'
             << "prf_hz=" << config.prf_hz << '\n'
             << "pulsewidth_s=" << config.pulsewidth_s << '\n'
             << "sweepbandwidth_hz=" << config.sweepbandwidth_hz << '\n'
             << "num_pulses=" << config.num_pulses << '\n'
             << "num_fasttime_samples=" << config.num_fasttime_samples << '\n'
             << "pc_ms=" << timing.pc_s * 1000.0 << '\n'
             << "mti_ms=" << timing.mti_s * 1000.0 << '\n'
             << "mtd_ms=" << timing.mtd_s * 1000.0 << '\n'
             << "cfar_ms=" << timing.cfar_s * 1000.0 << '\n'
             << "cluster_ms=" << timing.cluster_s * 1000.0 << '\n'
             << "num_detections=" << detections.size() << '\n';
    }

    // range_doppler_map.bin
    {
        std::ofstream bin(dwell_dir / "range_doppler_map.bin", std::ios::binary);
        if (!bin) {
            throw std::runtime_error("DetectionMapWriter: cannot open range_doppler_map.bin in " +
                                      dwell_dir.string());
        }
        const std::int32_t header[2] = {range_bins, doppler_bins};
        bin.write(reinterpret_cast<const char*>(header), sizeof(header));

        const std::size_t total = static_cast<std::size_t>(range_bins) * static_cast<std::size_t>(doppler_bins);
        bin.write(reinterpret_cast<const char*>(power_map.data()),
                   static_cast<std::streamsize>(total * sizeof(float)));
        bin.write(reinterpret_cast<const char*>(threshold_map.data()),
                   static_cast<std::streamsize>(total * sizeof(float)));
        bin.write(reinterpret_cast<const char*>(det_mask.data()),
                   static_cast<std::streamsize>(total * sizeof(int)));
    }

    // detections.csv
    {
        std::ofstream csv(dwell_dir / "detections.csv");
        if (!csv) {
            throw std::runtime_error("DetectionMapWriter: cannot open detections.csv in " +
                                      dwell_dir.string());
        }
        csv << "range_bin,doppler_bin,distance_m,speed_mps,peak_power\n";
        for (const Detection& det : detections) {
            csv << det.range_bin << ',' << det.doppler_bin << ',' << det.distance_m << ','
                << det.speed_mps << ',' << det.peak_power << '\n';
        }
    }
}

} // namespace radar::io

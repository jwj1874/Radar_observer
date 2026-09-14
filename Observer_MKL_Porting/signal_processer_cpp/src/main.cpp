#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "radar/io/detection_map_writer.hpp"
#include "radar/io/udp_signal_source.hpp"
#include "radar/pipeline.hpp"

namespace {

// radar.c's DEBUG build did this same running average (sum_process_time[]
// / sum_dwell_num) but printed it as a 7-line block every loop. Squeezing
// it into one line per dwell here, same numbers either way.
struct TimingLog {
    double sum_pc_s = 0.0;
    double sum_mti_s = 0.0;
    double sum_mtd_s = 0.0;
    double sum_cfar_s = 0.0;
    double sum_cluster_s = 0.0;
    double sum_total_s = 0.0;
    std::uint64_t count = 0;

    void record(std::uint32_t dwell_id, const radar::DwellTiming& t)
    {
        const double total_s = t.pc_s + t.mti_s + t.mtd_s + t.cfar_s + t.cluster_s;

        sum_pc_s += t.pc_s;
        sum_mti_s += t.mti_s;
        sum_mtd_s += t.mtd_s;
        sum_cfar_s += t.cfar_s;
        sum_cluster_s += t.cluster_s;
        sum_total_s += total_s;
        ++count;

        const double n = static_cast<double>(count);
        std::printf(
            "[TIMING] dwell %u: pc=%.3fms mti=%.3fms mtd=%.3fms cfar=%.3fms cluster=%.3fms total=%.3fms"
            "  |  avg(%llu): pc=%.3fms mti=%.3fms mtd=%.3fms cfar=%.3fms cluster=%.3fms total=%.3fms\n",
            dwell_id,
            t.pc_s * 1000.0, t.mti_s * 1000.0, t.mtd_s * 1000.0, t.cfar_s * 1000.0, t.cluster_s * 1000.0,
            total_s * 1000.0,
            static_cast<unsigned long long>(count),
            sum_pc_s / n * 1000.0, sum_mti_s / n * 1000.0, sum_mtd_s / n * 1000.0,
            sum_cfar_s / n * 1000.0, sum_cluster_s / n * 1000.0, sum_total_s / n * 1000.0);
    }
};

} // namespace

int main(int argc, char* argv[])
{
    if (argc != 5) {
        std::fprintf(stderr,
                      "Usage: %s <metadata.csv> <iq_listen_ip> <iq_listen_port> <output_dir>\n"
                      "  iq_listen_ip is informational only -- the UDP socket binds INADDR_ANY.\n",
                      argv[0]);
        return 1;
    }

    const std::string metadata_csv = argv[1];
    const std::string listen_ip = argv[2]; // just for the printout, bind() uses INADDR_ANY regardless
    const std::uint16_t listen_port = static_cast<std::uint16_t>(std::strtol(argv[3], nullptr, 10));
    const std::string output_dir = argv[4];

    std::printf("START RADAR DSP (MKL/C++ port)\n");
    std::printf("  metadata: %s\n", metadata_csv.c_str());
    std::printf("  listen:   %s:%u (UDP)\n", listen_ip.c_str(), listen_port);
    std::printf("  output:   %s\n", output_dir.c_str());

    try {
        auto source = std::make_unique<radar::io::UdpSignalSource>(metadata_csv, listen_port);
        const std::vector<radar::RadarConfig> configs = source->configs();

        auto writer = std::make_unique<radar::io::DetectionMapWriter>(output_dir);

        radar::RadarPipeline pipeline(std::move(source), configs, std::move(writer));

        TimingLog timing_log;
        while (true) {
            std::uint32_t dwell_id = 0;
            radar::DwellTiming timing;
            if (!pipeline.run_one_dwell(&dwell_id, &timing)) {
                std::fprintf(stderr, "[WARN] dwell dropped (I/O error or unmatched config)\n");
                continue;
            }
            timing_log.record(dwell_id, timing);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[FATAL] %s\n", e.what());
        return 1;
    }
}

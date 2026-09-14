#pragma once

#include <complex>
#include <cstdint>
#include <string>
#include <vector>

namespace radar {

// same fields as config_t in the old signal_io.h
struct RadarConfig {
    float fc_hz = 0.0f;
    float fs_hz = 0.0f;
    float prf_hz = 0.0f;
    float pulsewidth_s = 0.0f;
    float sweepbandwidth_hz = 0.0f;
    int num_pulses = 0;
    int num_fasttime_samples = 0;
    float c_mps = 299792458.0f;
};

// ICDHeader_t from signal_io.h. Has to line up byte-for-byte with
// signal_simulator's ICDHeader struct since it comes over the wire as a raw
// memcpy (see protocol.hpp).
struct IcdHeader {
    std::uint32_t dwell_id = 0;
    float phi = 0.0f;
    float fc_hz = 0.0f;
    float fs_hz = 0.0f;
    float prf_hz = 0.0f;
    float pulsewidth_s = 0.0f;
    float sweepbandwidth_hz = 0.0f;
    std::uint32_t num_pulse = 0;
    std::uint32_t num_sample = 0;
};

// like mtd_result_t but owns its buffers instead of pointing at malloc'd memory
struct DopplerResult {
    std::vector<std::complex<float>> doppler_map; // [range_bins x nfft], row-major
    std::vector<float> fd_axis;                   // [nfft]
    std::vector<float> vel_axis;                  // [nfft]
    int range_bins = 0;
    int nfft = 0;
};

// sig_processing_data_t plus the bin indices (original dropped these on the
// wire, but we need them to write out the range/doppler map)
struct Detection {
    int range_bin = 0;
    int doppler_bin = 0;
    float distance_m = 0.0f;
    float speed_mps = 0.0f;
    float peak_power = 0.0f;
};

// seconds per stage, one dwell's worth
struct DwellTiming {
    double pc_s = 0.0;
    double mti_s = 0.0;
    double mtd_s = 0.0;
    double cfar_s = 0.0;
    double cluster_s = 0.0;
};

} // namespace radar

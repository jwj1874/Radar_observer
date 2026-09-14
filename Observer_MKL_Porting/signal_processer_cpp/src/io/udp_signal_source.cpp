#include "radar/io/udp_signal_source.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include <arpa/inet.h>

#include "radar/protocol.hpp"

namespace radar::io {

namespace {

std::string trim(const std::string& s)
{
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

// same CSV format load_metadata_multi() in armpl_signal_io.c parsed --
// one or more configs, "---" line separates them
std::vector<RadarConfig> load_radar_configs(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open()) {
        throw std::runtime_error("UdpSignalSource: cannot open metadata CSV: " + path);
    }

    std::vector<RadarConfig> configs(1);
    std::size_t ci = 0;
    std::string line;

    while (std::getline(file, line)) {
        std::string trimmed = trim(line);
        if (trimmed.empty()) {
            continue;
        }
        if (trimmed.rfind("---", 0) == 0) {
            configs.emplace_back();
            ++ci;
            continue;
        }

        const auto comma = trimmed.find(',');
        if (comma == std::string::npos) {
            continue;
        }

        const std::string key = trim(trimmed.substr(0, comma));
        const std::string value = trim(trimmed.substr(comma + 1));
        RadarConfig& cfg = configs[ci];

        if (key == "fc_Hz") {
            cfg.fc_hz = std::stof(value);
        } else if (key == "fs_Hz") {
            cfg.fs_hz = std::stof(value);
        } else if (key == "PRF_Hz") {
            cfg.prf_hz = std::stof(value);
        } else if (key == "PulseWidth_s") {
            cfg.pulsewidth_s = std::stof(value);
        } else if (key == "SweepBandwidth_Hz") {
            cfg.sweepbandwidth_hz = std::stof(value);
        } else if (key == "NumPulses") {
            cfg.num_pulses = std::stoi(value);
        } else if (key == "NumFastTimeSamples") {
            cfg.num_fasttime_samples = std::stoi(value);
        }
    }

    for (const auto& cfg : configs) {
        if (cfg.fc_hz <= 0.0f || cfg.fs_hz <= 0.0f || cfg.prf_hz <= 0.0f ||
            cfg.num_pulses <= 0 || cfg.num_fasttime_samples <= 0) {
            throw std::runtime_error("UdpSignalSource: invalid or incomplete config in " + path);
        }
    }

    return configs;
}

} // namespace

UdpSignalSource::UdpSignalSource(const std::string& metadata_csv_path, std::uint16_t listen_port)
    : socket_(listen_port)
{
    configs_ = load_radar_configs(metadata_csv_path);

    rxsigs_.resize(configs_.size());
    for (std::size_t i = 0; i < configs_.size(); ++i) {
        const std::size_t count =
            static_cast<std::size_t>(configs_[i].num_fasttime_samples) * configs_[i].num_pulses;
        rxsigs_[i].resize(count);
        max_element_count_ = std::max(max_element_count_, count * 2); // I + Q floats
    }

    raw_buf_.resize(max_element_count_);
}

int UdpSignalSource::match_config(const IcdHeader& icd) const
{
    for (std::size_t i = 0; i < configs_.size(); ++i) {
        const RadarConfig& c = configs_[i];
        if (static_cast<int>(icd.num_pulse) == c.num_pulses &&
            static_cast<int>(icd.num_sample) == c.num_fasttime_samples &&
            icd.fc_hz == c.fc_hz &&
            icd.fs_hz == c.fs_hz &&
            icd.prf_hz == c.prf_hz &&
            icd.pulsewidth_s == c.pulsewidth_s &&
            icd.sweepbandwidth_hz == c.sweepbandwidth_hz) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool UdpSignalSource::receive_dwell(IcdHeader& icd,
                                     RadarConfig& matched_config,
                                     std::span<const std::complex<float>>& iq)
{
    using protocol::WireIcdHeader;
    using protocol::WirePacketHeader;

    std::array<std::uint8_t, 1500> packet{};
    std::uint32_t received_count = 0;
    std::uint32_t total_packets = 0;
    const std::size_t total_expected_bytes = max_element_count_ * sizeof(float);

    std::fill(raw_buf_.begin(), raw_buf_.end(), 0.0f);

    while (true) {
        const ssize_t n = socket_.receive(packet);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            return false;
        }
        if (static_cast<std::size_t>(n) < sizeof(WirePacketHeader)) {
            continue; // short/garbage packet
        }

        WirePacketHeader header{};
        std::memcpy(&header, packet.data(), sizeof(header));
        header.dwell_id = ntohl(header.dwell_id);
        header.packet_id = ntohl(header.packet_id);
        header.packet_count = ntohl(header.packet_count);
        header.payload_size = ntohl(header.payload_size);
        header.file_size = ntohl(header.file_size);

        const std::uint8_t* payload_ptr = packet.data() + sizeof(WirePacketHeader);

        if (header.packet_id == protocol::kIcdPacketId) {
            WireIcdHeader wire{};
            std::memcpy(&wire, payload_ptr, sizeof(wire));

            icd.dwell_id = wire.dwell_id;
            icd.phi = wire.phi;
            icd.fc_hz = wire.fc_hz;
            icd.fs_hz = wire.fs_hz;
            icd.prf_hz = wire.prf_hz;
            icd.pulsewidth_s = wire.pulsewidth_s;
            icd.sweepbandwidth_hz = wire.sweepbandwidth_hz;
            icd.num_pulse = wire.num_pulse;
            icd.num_sample = wire.num_sample;

            std::fill(raw_buf_.begin(), raw_buf_.end(), 0.0f);
            received_count = 0;
            total_packets = 0;
            continue;
        }

        if (total_packets == 0) {
            total_packets = header.packet_count;
        }

        const std::size_t write_pos_bytes =
            static_cast<std::size_t>(header.packet_id) * protocol::kMaxPayloadSize;
        const std::size_t data_len = static_cast<std::size_t>(n) - sizeof(WirePacketHeader);

        if (write_pos_bytes + data_len <= total_expected_bytes) {
            std::memcpy(reinterpret_cast<std::uint8_t*>(raw_buf_.data()) + write_pos_bytes,
                        payload_ptr, data_len);
        }
        ++received_count;

        if (total_packets > 0 && received_count >= total_packets) {
            break;
        }
    }

    const int matched = match_config(icd);
    if (matched < 0) {
        return false; // caller can log + retry on the next dwell
    }

    matched_config = configs_[static_cast<std::size_t>(matched)];
    const int rows = matched_config.num_fasttime_samples; // fast time
    const int cols = matched_config.num_pulses;
    auto& rxsig = rxsigs_[static_cast<std::size_t>(matched)];

    for (int p = 0; p < cols; ++p) {
        for (int s = 0; s < rows; ++s) {
            const std::size_t idx = static_cast<std::size_t>(p) * rows + s;
            const std::size_t bidx = 2u * idx;
            rxsig[idx] = std::complex<float>(raw_buf_[bidx], raw_buf_[bidx + 1]);
        }
    }

    iq = std::span<const std::complex<float>>(rxsig);
    return true;
}

const std::vector<RadarConfig>& UdpSignalSource::configs() const
{
    return configs_;
}

} // namespace radar::io

#pragma once

#include <complex>
#include <cstdint>
#include <string>
#include <vector>

#include "radar/interfaces/signal_source.hpp"
#include "radar/udp_socket.hpp"

namespace radar::io {

// loads one or more radar configs from a CSV ("---" separated, same format
// armpl_signal_io.c used), then pulls dwells off the wire. Kept the exact
// same UDP protocol as signal_simulator so it can drive this without any
// changes on that side.
class UdpSignalSource final : public ISignalSource {
public:
    UdpSignalSource(const std::string& metadata_csv_path, std::uint16_t listen_port);

    bool receive_dwell(IcdHeader& icd,
                        RadarConfig& matched_config,
                        std::span<const std::complex<float>>& iq) override;

    const std::vector<RadarConfig>& configs() const;

private:
    int match_config(const IcdHeader& icd) const;

    UdpServerSocket socket_;
    std::vector<RadarConfig> configs_;
    std::vector<std::vector<std::complex<float>>> rxsigs_; // one persistent buffer per config
    std::vector<float> raw_buf_;                            // scratch I/Q deinterleave buffer
    std::size_t max_element_count_ = 0;                      // float count in raw_buf_
};

} // namespace radar::io

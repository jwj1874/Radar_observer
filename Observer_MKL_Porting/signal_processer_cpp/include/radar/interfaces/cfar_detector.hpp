#pragma once

#include <span>

#include "radar/types.hpp"

namespace radar {

// CA-CFAR over the range/doppler map. armpl_cfar.c didn't use any ArmPL
// calls either, so this is just a straight port to C++.
class ICfarDetector {
public:
    virtual ~ICfarDetector() = default;

    virtual void process(const DopplerResult& doppler,
                          std::span<float> power_map,
                          std::span<float> threshold_map,
                          std::span<int> det_mask,
                          double& elapsed_seconds) = 0;

    virtual int num_range_bins() const = 0;
    virtual int num_doppler_bins() const = 0;
};

} // namespace radar

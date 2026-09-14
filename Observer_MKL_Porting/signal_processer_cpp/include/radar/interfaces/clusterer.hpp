#pragma once

#include <span>
#include <vector>

#include "radar/types.hpp"

namespace radar {

// flood-fills connected CFAR hits into blobs, keeps the peak of each blob,
// returns the strongest N sorted by power. Same algorithm as armpl_cluster.c.
class IClusterer {
public:
    virtual ~IClusterer() = default;

    virtual std::vector<Detection> process(std::span<const int> det_mask,
                                            std::span<const float> power_map,
                                            const DopplerResult& doppler,
                                            int max_targets,
                                            double& elapsed_seconds) = 0;
};

} // namespace radar

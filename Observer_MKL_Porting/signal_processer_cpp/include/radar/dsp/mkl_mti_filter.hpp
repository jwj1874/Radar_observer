#pragma once

#include "radar/interfaces/mti_filter.hpp"

namespace radar::mkl {

// same as armpl_mti.c -- pulse canceller (1st or 2nd order), per range bin.
// just swapped the Fortran BLAS calls (ccopy_/caxpy_) for CBLAS.
class MklMtiFilter final : public IMtiFilter {
public:
    MklMtiFilter(int range_bins, int num_pulses, int order);

    void process(std::span<const std::complex<float>> x,
                 std::span<std::complex<float>> y,
                 double& elapsed_seconds) override;

private:
    int range_bins_;
    int num_pulses_;
    int order_; // 1 or 2
};

} // namespace radar::mkl

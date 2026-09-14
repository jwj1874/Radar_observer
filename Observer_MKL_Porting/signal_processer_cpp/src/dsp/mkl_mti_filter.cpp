#include "radar/dsp/mkl_mti_filter.hpp"

#include <chrono>
#include <stdexcept>

#include <mkl.h>

namespace radar::mkl {

MklMtiFilter::MklMtiFilter(int range_bins, int num_pulses, int order)
    : range_bins_(range_bins), num_pulses_(num_pulses), order_(order)
{
    if (range_bins_ <= 0 || num_pulses_ <= 0) {
        throw std::runtime_error("MklMtiFilter: invalid dimensions");
    }
    if (order_ != 1 && order_ != 2) {
        throw std::runtime_error("MklMtiFilter: order must be 1 or 2");
    }
}

void MklMtiFilter::process(std::span<const std::complex<float>> x,
                            std::span<std::complex<float>> y,
                            double& elapsed_seconds)
{
    const auto start = std::chrono::steady_clock::now();

    if (order_ == 1) {
        const std::complex<float> alpha(-1.0f, 0.0f);
        const MKL_INT n = num_pulses_ - 1;

        for (int r = 0; r < range_bins_; ++r) {
            const std::size_t row = static_cast<std::size_t>(r) * static_cast<std::size_t>(num_pulses_);
            // y[r, 1:] = x[r, 1:] - x[r, 0:-1]
            cblas_ccopy(n, x.data() + row + 1, 1, y.data() + row + 1, 1);
            cblas_caxpy(n, &alpha, x.data() + row, 1, y.data() + row + 1, 1);
        }
    } else {
        const std::complex<float> alpha_m2(-2.0f, 0.0f);
        const std::complex<float> alpha_p1(1.0f, 0.0f);
        const MKL_INT n = num_pulses_ - 2;

        for (int r = 0; r < range_bins_; ++r) {
            const std::size_t row = static_cast<std::size_t>(r) * static_cast<std::size_t>(num_pulses_);
            // y[r, 2:] = x[r, 2:] - 2*x[r, 1:-1] + x[r, 0:-2]
            cblas_ccopy(n, x.data() + row + 2, 1, y.data() + row + 2, 1);
            cblas_caxpy(n, &alpha_m2, x.data() + row + 1, 1, y.data() + row + 2, 1);
            cblas_caxpy(n, &alpha_p1, x.data() + row, 1, y.data() + row + 2, 1);
        }
    }

    elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

} // namespace radar::mkl

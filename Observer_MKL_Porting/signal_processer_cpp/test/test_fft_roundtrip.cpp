// quick sanity check on FftPlan: forward then backward should give back
// the original signal, scaled by N (DFTI doesn't normalize automatically)
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "radar/mkl/fft_plan.hpp"

int main()
{
    constexpr int n = 64;
    std::vector<std::complex<float>> signal(n);
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i);
        signal[i] = std::complex<float>(std::cos(0.2f * t), std::sin(0.2f * t));
    }

    radar::mkl::FftPlan fwd(n, /*in_place=*/false);
    radar::mkl::FftPlan inv(n, /*in_place=*/false);

    std::vector<std::complex<float>> freq(n);
    std::vector<std::complex<float>> recovered(n);

    fwd.forward(signal.data(), freq.data());
    inv.backward(freq.data(), recovered.data());

    float max_err = 0.0f;
    for (int i = 0; i < n; ++i) {
        const std::complex<float> expected = signal[i] * static_cast<float>(n);
        const float err = std::abs(recovered[i] - expected);
        max_err = std::max(max_err, err);
    }

    std::printf("max round-trip error (scaled by N): %g\n", max_err);
    if (max_err > 1e-2f) {
        std::fprintf(stderr, "FAIL: round-trip error too large\n");
        return 1;
    }
    std::printf("PASS\n");
    return 0;
}

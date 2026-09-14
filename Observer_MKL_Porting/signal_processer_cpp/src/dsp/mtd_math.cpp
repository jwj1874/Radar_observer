#include "radar/dsp/mtd_math.hpp"

#include <cmath>
#include <numbers>

namespace radar::dsp {

void build_hamming_window(std::span<float> win)
{
    const int n = static_cast<int>(win.size());
    if (n == 1) {
        win[0] = 1.0f;
        return;
    }

    const float two_pi = 2.0f * static_cast<float>(std::numbers::pi);
    for (int i = 0; i < n; ++i) {
        win[static_cast<std::size_t>(i)] =
            0.54f - 0.46f * std::cos(two_pi * static_cast<float>(i) / static_cast<float>(n - 1));
    }
}

int mtd_validate_input(int range_bins, int num_pulses, int nfft, float prf, float fc, float c)
{
    if (range_bins <= 0 || num_pulses <= 0 || nfft <= 0) {
        return -1;
    }
    if (prf <= 0.0f || fc <= 0.0f || c <= 0.0f) {
        return -2;
    }
    if (nfft < num_pulses) {
        return -3;
    }
    if ((nfft % 2) != 0) {
        return -4;
    }
    return 0;
}

} // namespace radar::dsp

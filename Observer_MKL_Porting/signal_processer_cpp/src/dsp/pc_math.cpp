#include "radar/dsp/pc_math.hpp"

#include <cmath>
#include <numbers>
#include <vector>

namespace radar::dsp {

double safe_acosh(double x)
{
    if (x < 1.0) {
        x = 1.0;
    }
    return std::log(x + std::sqrt(x * x - 1.0));
}

int next_pow2(int x)
{
    int p = 1;
    while (p < x) {
        p <<= 1;
    }
    return p;
}

int pc_num_pulse_samples(float fs_hz, float pulsewidth_s)
{
    if (fs_hz <= 0.0f || pulsewidth_s <= 0.0f) {
        return -1;
    }
    return static_cast<int>(std::lround(fs_hz * pulsewidth_s));
}

int build_taylor_window(std::span<float> w, int nbar, float sll_db)
{
    const int L = static_cast<int>(w.size());
    if (L <= 0 || nbar <= 0) {
        return -1;
    }

    if (L == 1) {
        w[0] = 1.0f;
        return 0;
    }

    if (nbar == 1) {
        for (float& v : w) {
            v = 1.0f;
        }
        return 0;
    }

    const double pi = std::numbers::pi;
    const double A = safe_acosh(std::pow(10.0, std::fabs(static_cast<double>(sll_db)) / 20.0)) / pi;
    const double sigma2 =
        (static_cast<double>(nbar) * nbar) / (A * A + (nbar - 0.5) * (nbar - 0.5));

    std::vector<double> Fm(static_cast<std::size_t>(nbar - 1));

    for (int m = 1; m <= nbar - 1; ++m) {
        double numer = 1.0;
        double denom = 1.0;
        for (int n = 1; n <= nbar - 1; ++n) {
            numer *= 1.0 - (static_cast<double>(m) * m) /
                                (sigma2 * (A * A + (n - 0.5) * (n - 0.5)));
            if (n != m) {
                denom *= 1.0 - (static_cast<double>(m) * m) / (static_cast<double>(n) * n);
            }
        }
        const double sign = (m & 1) ? 1.0 : -1.0;
        Fm[static_cast<std::size_t>(m - 1)] = 0.5 * sign * numer / denom;
    }

    for (int n = 0; n < L; ++n) {
        const double x = (n - 0.5 * (L - 1)) / static_cast<double>(L);
        double sum = 1.0;
        for (int m = 1; m <= nbar - 1; ++m) {
            sum += 2.0 * Fm[static_cast<std::size_t>(m - 1)] * std::cos(2.0 * pi * m * x);
        }
        w[static_cast<std::size_t>(n)] = static_cast<float>(sum);
    }

    return 0;
}

int build_lfm_reference(const RadarConfig& cfg, std::span<std::complex<float>> wav)
{
    if (wav.empty()) {
        return -1;
    }
    if (cfg.fs_hz <= 0.0f || cfg.pulsewidth_s <= 0.0f || cfg.sweepbandwidth_hz <= 0.0f) {
        return -2;
    }

    const float fs = cfg.fs_hz;
    const float T = cfg.pulsewidth_s;
    const float B = cfg.sweepbandwidth_hz;
    const float mu = B / T;
    const int n = static_cast<int>(wav.size());

    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / fs;
        const float phase = static_cast<float>(std::numbers::pi) * mu * t * t;
        wav[static_cast<std::size_t>(i)] = std::complex<float>(std::cos(phase), std::sin(phase));
    }

    return 0;
}

int build_matched_filter(bool use_window,
                          int taylor_nbar,
                          float taylor_sll_db,
                          std::span<const std::complex<float>> wav,
                          std::span<std::complex<float>> h)
{
    if (wav.empty() || h.empty() || wav.size() != h.size()) {
        return -1;
    }

    const int num_pulse_samp = static_cast<int>(wav.size());
    std::vector<float> win;

    if (use_window) {
        win.resize(static_cast<std::size_t>(num_pulse_samp));

        if (taylor_nbar <= 0) {
            taylor_nbar = 30; // matches the MATLAB reference code
        }
        if (taylor_sll_db == 0.0f) {
            taylor_sll_db = 30.0f;
        }

        if (build_taylor_window(win, taylor_nbar, taylor_sll_db) < 0) {
            return -3;
        }
    }

    for (int i = 0; i < num_pulse_samp; ++i) {
        const int src = num_pulse_samp - 1 - i;
        const float scale = use_window ? win[static_cast<std::size_t>(src)] : 1.0f;
        // conj(pls .* win) then fliplr
        h[static_cast<std::size_t>(i)] = std::conj(wav[static_cast<std::size_t>(src)] * scale);
    }

    return 0;
}

} // namespace radar::dsp

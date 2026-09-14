#pragma once

#include <complex>
#include <span>

#include "radar/types.hpp"

// pulse-compression math, split out from armpl_pc.c's helper functions.
// none of this needs MKL so it's easy to unit test on its own
// (test/test_pc_math.cpp) and any other backend could reuse it too.
namespace radar::dsp {

double safe_acosh(double x);
int next_pow2(int x);

// Returns -1 if fs_hz/pulsewidth_s are non-positive.
int pc_num_pulse_samples(float fs_hz, float pulsewidth_s);

// Fills w (size L = w.size()) with a Taylor window. nbar/sll_db follow the
// same convention as MATLAB's taylorwin(L, nbar, sll_db). Returns 0 on
// success, negative on invalid input.
int build_taylor_window(std::span<float> w, int nbar, float sll_db);

// Fills wav (size = num_pulse_samples) with the LFM reference chirp for cfg.
// Returns 0 on success, negative on invalid input.
int build_lfm_reference(const RadarConfig& cfg, std::span<std::complex<float>> wav);

// h.size() must equal wav.size(). Builds the (optionally Taylor-windowed)
// matched filter: h[i] = conj(wav[N-1-i] * window[N-1-i]).
// Returns 0 on success, negative on invalid input.
int build_matched_filter(bool use_window,
                          int taylor_nbar,
                          float taylor_sll_db,
                          std::span<const std::complex<float>> wav,
                          std::span<std::complex<float>> h);

} // namespace radar::dsp

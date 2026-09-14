#pragma once

#include <span>

// same idea as pc_math.hpp -- the non-MKL bits of armpl_mtd.c pulled out
// so they're testable on their own.
namespace radar::dsp {

// Fills win (size n = win.size()) with a Hamming window.
void build_hamming_window(std::span<float> win);

// Returns 0 if range_bins/num_pulses/nfft/prf/fc/c are consistent
// (nfft >= num_pulses, nfft even, all positive), a negative error code
// otherwise -- same checks and codes as armpl_mtd.c's mtd_validate_input.
int mtd_validate_input(int range_bins, int num_pulses, int nfft, float prf, float fc, float c);

} // namespace radar::dsp

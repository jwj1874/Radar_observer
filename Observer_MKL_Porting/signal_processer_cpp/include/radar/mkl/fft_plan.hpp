#pragma once

#include <complex>

#include <mkl_dfti.h>

namespace radar::mkl {

// wraps a 1-D single-precision complex DFTI descriptor. The old FFTW code
// needed a separate plan for forward and for backward; DFTI lets one
// committed descriptor do both, which is nice. Not safe to commit
// concurrently, but calling ComputeForward/Backward from multiple threads
// on an already-committed descriptor (each on its own buffer) is fine --
// that's still the "one plan per thread" setup the old fftwf code used
// (see MklPulseCompressor / MklDopplerProcessor), I just didn't bother
// relying on cross-thread compute being safe without testing it myself.
class FftPlan {
public:
    // in_place: are forward()/backward() going to get one buffer or two?
    FftPlan(int n, bool in_place);
    ~FftPlan();

    FftPlan(const FftPlan&) = delete;
    FftPlan& operator=(const FftPlan&) = delete;

    FftPlan(FftPlan&& other) noexcept;
    FftPlan& operator=(FftPlan&& other) noexcept;

    void forward(std::complex<float>* data);
    void forward(const std::complex<float>* in, std::complex<float>* out);
    void backward(std::complex<float>* data);
    void backward(const std::complex<float>* in, std::complex<float>* out);

private:
    static void check(MKL_LONG status, const char* what);

    DFTI_DESCRIPTOR_HANDLE handle_ = nullptr;
};

} // namespace radar::mkl

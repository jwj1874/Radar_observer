#include "radar/mkl/fft_plan.hpp"

#include <stdexcept>
#include <string>

#include <mkl.h>

namespace radar::mkl {

FftPlan::FftPlan(int n, bool in_place)
{
    MKL_LONG status = DftiCreateDescriptor(&handle_, DFTI_SINGLE, DFTI_COMPLEX, 1,
                                            static_cast<MKL_LONG>(n));
    check(status, "DftiCreateDescriptor");

    if (!in_place) {
        status = DftiSetValue(handle_, DFTI_PLACEMENT, DFTI_NOT_INPLACE);
        check(status, "DftiSetValue(DFTI_PLACEMENT)");
    }

    status = DftiCommitDescriptor(handle_);
    check(status, "DftiCommitDescriptor");
}

FftPlan::~FftPlan()
{
    if (handle_) {
        DftiFreeDescriptor(&handle_);
    }
}

FftPlan::FftPlan(FftPlan&& other) noexcept : handle_(other.handle_)
{
    other.handle_ = nullptr;
}

FftPlan& FftPlan::operator=(FftPlan&& other) noexcept
{
    if (this != &other) {
        if (handle_) {
            DftiFreeDescriptor(&handle_);
        }
        handle_ = other.handle_;
        other.handle_ = nullptr;
    }
    return *this;
}

void FftPlan::forward(std::complex<float>* data)
{
    check(DftiComputeForward(handle_, data), "DftiComputeForward");
}

void FftPlan::forward(const std::complex<float>* in, std::complex<float>* out)
{
    check(DftiComputeForward(handle_, const_cast<std::complex<float>*>(in), out),
          "DftiComputeForward");
}

void FftPlan::backward(std::complex<float>* data)
{
    check(DftiComputeBackward(handle_, data), "DftiComputeBackward");
}

void FftPlan::backward(const std::complex<float>* in, std::complex<float>* out)
{
    check(DftiComputeBackward(handle_, const_cast<std::complex<float>*>(in), out),
          "DftiComputeBackward");
}

void FftPlan::check(MKL_LONG status, const char* what)
{
    if (status != DFTI_NO_ERROR && !DftiErrorClass(status, DFTI_NO_ERROR)) {
        throw std::runtime_error(std::string(what) + " failed: " + DftiErrorMessage(status));
    }
}

} // namespace radar::mkl

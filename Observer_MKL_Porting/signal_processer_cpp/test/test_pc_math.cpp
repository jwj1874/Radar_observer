// same expected values as the UNIT_TEST block in the old armpl_pc.c --
// if these still pass, the port didn't change the math.
#include <array>
#include <cmath>
#include <cstdio>

#include "radar/dsp/pc_math.hpp"

namespace {

constexpr float kEps = 1e-3f;
int g_failures = 0;

void check(bool cond, const char* what)
{
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
    }
}

} // namespace

int main()
{
    using namespace radar::dsp;

    check(std::fabs(safe_acosh(5.0) - 2.29243) < kEps, "safe_acosh(5.0)");
    check(std::fabs(safe_acosh(0.0) - 0.0) < kEps, "safe_acosh(0.0) clamps to 1.0 -> 0.0");

    check(next_pow2(1) == 1, "next_pow2(1)");
    check(next_pow2(4) == 4, "next_pow2(4)");
    check(next_pow2(1001) == 1024, "next_pow2(1001)");

    check(pc_num_pulse_samples(0.0f, 1.0e-6f) == -1, "pc_num_pulse_samples fs=0");
    check(pc_num_pulse_samples(1.0e7f, 0.0f) == -1, "pc_num_pulse_samples pw=0");
    check(pc_num_pulse_samples(1.0e7f, 1.0e-6f) == 10, "pc_num_pulse_samples nominal");

    {
        const std::array<float, 10> answer = {0.40400f, 0.69608f, 1.02498f, 1.30427f, 1.46476f,
                                               1.46476f, 1.30427f, 1.02498f, 0.69608f, 0.40400f};
        std::array<float, 10> w{};
        build_taylor_window(w, 30, -30.0f);
        for (std::size_t i = 0; i < w.size(); ++i) {
            check(std::fabs(w[i] - answer[i]) < kEps, "build_taylor_window nominal");
        }
    }

    {
        std::array<float, 1> w{};
        build_taylor_window(w, 30, -30.0f);
        check(std::fabs(w[0] - 1.0f) < kEps, "build_taylor_window L=1");
    }

    {
        std::array<float, 10> w{};
        build_taylor_window(w, 1, -30.0f);
        for (float v : w) {
            check(std::fabs(v - 1.0f) < kEps, "build_taylor_window nbar=1");
        }
    }

    {
        std::span<float> empty;
        check(build_taylor_window(empty, 0, -30.0f) == -1, "build_taylor_window invalid");
    }

    if (g_failures == 0) {
        std::printf("PASS (%d checks)\n", 13);
        return 0;
    }
    std::fprintf(stderr, "%d check(s) failed\n", g_failures);
    return 1;
}

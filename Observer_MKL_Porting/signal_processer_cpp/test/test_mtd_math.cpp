// same deal as test_pc_math.cpp, but for armpl_mtd.c's UNIT_TEST values
#include <array>
#include <cmath>
#include <cstdio>

#include "radar/dsp/mtd_math.hpp"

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

    check(mtd_validate_input(1001, 512, 512, 1e4f, 10e9f, 299792458.0f) == 0, "validate all valid");
    check(mtd_validate_input(0, 0, 0, 1e4f, 10e9f, 299792458.0f) == -1, "validate size invalid");
    check(mtd_validate_input(1001, 512, 512, 0.0f, 0.0f, 0.0f) == -2, "validate values invalid");
    check(mtd_validate_input(1001, 512, 256, 1e4f, 10e9f, 299792458.0f) == -3, "validate nfft < num_pulses");
    check(mtd_validate_input(1001, 512, 515, 1e4f, 10e9f, 299792458.0f) == -4, "validate nfft odd");

    {
        const std::array<float, 10> answer = {0.08000f, 0.18762f, 0.46012f, 0.77000f, 0.97226f,
                                               0.97226f, 0.77000f, 0.46012f, 0.18762f, 0.08000f};
        std::array<float, 10> w{};
        build_hamming_window(w);
        for (std::size_t i = 0; i < w.size(); ++i) {
            check(std::fabs(w[i] - answer[i]) < kEps, "build_hamming_window nominal");
        }
    }

    {
        std::array<float, 1> w{};
        build_hamming_window(w);
        check(std::fabs(w[0] - 1.0f) < kEps, "build_hamming_window n=1");
    }

    if (g_failures == 0) {
        std::printf("PASS\n");
        return 0;
    }
    std::fprintf(stderr, "%d check(s) failed\n", g_failures);
    return 1;
}

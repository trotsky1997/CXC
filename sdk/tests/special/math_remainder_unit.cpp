// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;

// Volatile function-pointer calls exercise the linked cxlibc symbols even
// when the standard headers provide compiler-builtin overloads.
static double (*volatile call_fmod)(double, double) noexcept = &std::fmod;
static float (*volatile call_fmodf)(float, float) noexcept = &std::fmodf;
static double (*volatile call_remainder)(double, double) noexcept = &std::remainder;
static float (*volatile call_remainderf)(float, float) noexcept = &std::remainderf;
int main() {
    expect(call_fmod(5.0, 2.0) == 1.0 && call_fmod(-5.0, 2.0) == -1.0);
    expect(call_fmod(5.0, -2.0) == 1.0 && call_fmod(-5.0, -2.0) == -1.0);
    expect(call_remainder(5.0, 2.0) == 1.0); // quotient 2 is even
    expect(call_remainder(7.0, 2.0) == -1.0); // quotient 4 is even
    expect(call_remainder(3.0, 2.0) == -1.0 && call_remainder(1.0, 2.0) == 1.0);
    expect(call_remainder(-7.0, 2.0) == 1.0 && call_remainder(7.0, -2.0) == -1.0);
    expect(call_remainder(0.75, 1.0) == -0.25 && call_remainder(0.5, 1.0) == 0.5);
    expect(call_remainder(1.5, 2.0) == -0.5);
    expect(call_fmod(0x1.8p-1073, 0x1p-1073) == 0x1p-1074);
    expect(call_remainder(0x1.8p-1073, 0x1p-1073) == -0x1p-1074);
    expect(same(call_remainder(-4.0, 2.0), 0x8000000000000000ull));
    expect(call_fmod(1.0, value<double>(0x7ff0000000000000ull)) == 1.0);
    errno = 0;
    expect(same(call_fmod(1.0, 0.0), 0x7ff8000000000000ull) && errno == EDOM);
    errno = 0;
    expect(same(call_remainder(value<double>(0x7ff0000000000000ull), 2.0), 0x7ff8000000000000ull) && errno == EDOM);
    errno = 17;
    expect(same(call_remainder(value<double>(0x7ff8123456789abcull), 2.0), 0x7ff8123456789abcull) && errno == 17);
    expect(call_fmodf(5.0f, 2.0f) == 1.0f && call_remainderf(7.0f, 2.0f) == -1.0f);
    expect(same(call_remainderf(-0.0f, 1.0f), 0x80000000u));
    return finish();
}

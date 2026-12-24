// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;

// Volatile function-pointer calls exercise the linked cxlibc symbols even
// when the standard headers provide compiler-builtin overloads.
static double (*volatile call_frexp)(double, int*) noexcept = &std::frexp;
static float (*volatile call_frexpf)(float, int*) noexcept = &std::frexpf;
static double (*volatile call_ldexp)(double, int) noexcept = &std::ldexp;
static double (*volatile call_scalbn)(double, int) noexcept = &std::scalbn;
static float (*volatile call_scalbnf)(float, int) noexcept = &std::scalbnf;
static double (*volatile call_modf)(double, double*) noexcept = &std::modf;
static float (*volatile call_modff)(float, float*) noexcept = &std::modff;
int main() {
    int exponent = 77;
    expect(call_frexp(8.0, &exponent) == 0.5 && exponent == 4);
    expect(call_frexp(-0x1p-1074, &exponent) == -0.5 && exponent == -1073);
    expect(call_frexp(0x1.fffffffffffffp1023, &exponent) == 0x1.fffffffffffffp-1 && exponent == 1024);
    expect(same(call_frexp(-0.0, &exponent), 0x8000000000000000ull) && exponent == 0);
    expect(call_frexpf(0x1p-149f, &exponent) == 0.5f && exponent == -148);
    expect(call_ldexp(-0.5, 2) == -2.0 && call_scalbn(0.75, 3) == 6.0);
    errno = 9;
    expect(same(call_scalbn(1.0, -1074), 1ull) && errno == 9);
    errno = 0;
    expect(same(call_scalbn(1.0, -1075), 0ull) && errno == ERANGE);
    errno = 0;
    expect(same(call_scalbn(3.0, -1075), 2ull) && errno == ERANGE);
    errno = 0;
    expect(same(call_ldexp(-1.0, __INT_MAX__), 0xfff0000000000000ull) && errno == ERANGE);
    errno = 0;
    expect(same(call_ldexp(-1.0, -__INT_MAX__ - 1), 0x8000000000000000ull) && errno == ERANGE);
    expect(same(call_scalbnf(1.0f, -149), 1u));
    double whole = 77;
    expect(call_modf(-3.25, &whole) == -0.25 && whole == -3.0);
    expect(call_modf(0.875, &whole) == 0.875 && same(whole, 0ull));
    expect(same(call_modf(-3.0, &whole), 0x8000000000000000ull) && whole == -3.0);
    expect(same(call_modf(-0.0, &whole), 0x8000000000000000ull) && same(whole, 0x8000000000000000ull));
    expect(same(call_modf(value<double>(0xfff0000000000000ull), &whole), 0x8000000000000000ull) &&
           same(whole, 0xfff0000000000000ull));
    float fwhole = 0;
    expect(call_modff(-3.25f, &fwhole) == -0.25f && fwhole == -3.0f);
    return finish();
}

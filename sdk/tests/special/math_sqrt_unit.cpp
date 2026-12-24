// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;

// Volatile function-pointer calls exercise the linked cxlibc symbols even
// when the standard headers provide compiler-builtin overloads.
static double (*volatile call_sqrt)(double) noexcept = &std::sqrt;
static float (*volatile call_sqrtf)(float) noexcept = &std::sqrtf;
int main() {
    expect(same(call_sqrt(0.0), 0ull) && same(call_sqrt(-0.0), 0x8000000000000000ull));
    expect(call_sqrt(1.0) == 1.0 && call_sqrt(4.0) == 2.0 && call_sqrt(9.0) == 3.0);
    expect(same(call_sqrt(2.0), 0x3ff6a09e667f3bcdull));
    expect(call_sqrt(0x1p-1074) == 0x1p-537);
    expect(call_sqrt(0x1p-1022) == 0x1p-511);
    expect(call_sqrt(0x1p1022) == 0x1p511);
    expect(same(call_sqrt(value<double>(0x7ff0000000000000ull)), 0x7ff0000000000000ull));
    errno = 17;
    expect(same(call_sqrt(value<double>(0xfff8123456789abcull)), 0xfff8123456789abcull) && errno == 17);
    errno = 0;
    expect(same(call_sqrt(-1.0), 0x7ff8000000000000ull) && errno == EDOM);
    errno = 0;
    expect(same(call_sqrt(value<double>(0xfff0000000000000ull)), 0x7ff8000000000000ull) && errno == EDOM);
    expect(same(call_sqrtf(2.0f), 0x3fb504f3u));
    expect(same(call_sqrtf(0x1p-149f), 0x1a3504f3u));
    expect(call_sqrtf(4.0f) == 2.0f && call_sqrtf(0x1p-126f) == 0x1p-63f);
    expect(same(call_sqrtf(-0.0f), 0x80000000u));
    return finish();
}

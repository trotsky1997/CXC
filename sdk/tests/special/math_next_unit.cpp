// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;

// Volatile function-pointer calls exercise the linked cxlibc symbols even
// when the standard headers provide compiler-builtin overloads.
static double (*volatile call_nextafter)(double, double) noexcept = &std::nextafter;
static float (*volatile call_nextafterf)(float, float) noexcept = &std::nextafterf;
static int (*volatile call_ilogb)(double) noexcept = &std::ilogb;
static int (*volatile call_ilogbf)(float) noexcept = &std::ilogbf;
static double (*volatile call_logb)(double) noexcept = &std::logb;
static float (*volatile call_logbf)(float) noexcept = &std::logbf;
int main() {
    expect(same(call_nextafter(0.0, 1.0), 1ull));
    expect(same(call_nextafter(-0.0, -1.0), 0x8000000000000001ull));
    expect(same(call_nextafter(0.0, -0.0), 0x8000000000000000ull));
    expect(call_nextafter(1.0, 2.0) == 0x1.0000000000001p0);
    expect(call_nextafter(-1.0, 0.0) == -0x1.fffffffffffffp-1);
    expect(call_ilogb(0x1p-1074) == -1074 && call_ilogb(0x1p-1022) == -1022);
    expect(call_ilogbf(0x1p-149f) == -149 && call_ilogbf(0x1p-126f) == -126);
    expect(call_ilogb(8.0) == 3 && call_ilogbf(0.5f) == -1);
    expect(call_logb(-8.0) == 3.0 && call_logbf(0.5f) == -1.0f);
    errno = 0;
    expect(same(call_nextafter(0x1.fffffffffffffp1023, value<double>(0x7ff0000000000000ull)),
                0x7ff0000000000000ull) && errno == ERANGE);
    errno = 17;
    expect(call_nextafter(value<double>(0x7ff0000000000000ull), 0.0) == 0x1.fffffffffffffp1023 && errno == 17);
    errno = 0;
    expect(same(call_nextafter(0x1p-1074, 0.0), 0ull) && errno == ERANGE);
    errno = 0;
    expect(call_ilogb(0.0) == FP_ILOGB0 && errno == EDOM);
    errno = 0;
    expect(call_ilogb(value<double>(0x7ff8000000000000ull)) == FP_ILOGBNAN && errno == EDOM);
    errno = 0;
    expect(call_ilogb(value<double>(0x7ff0000000000000ull)) == __INT_MAX__ && errno == EDOM);
    errno = 0;
    expect(same(call_logb(0.0), 0xfff0000000000000ull) && errno == ERANGE);
    expect(same(call_nextafterf(0.0f, -1.0f), 0x80000001u));
    return finish();
}

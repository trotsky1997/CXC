// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>

namespace {
int failures = 0;
void expect(bool condition) noexcept {
    if (!condition) ++failures;
}
}

int main() {
    const long double inf = __builtin_huge_vall();
    const double dinf = __builtin_huge_val();
    const float finf = __builtin_huge_valf();
    const long double nan = __builtin_nanl("");

    expect(nexttoward(1.0, 2.0L) == 1.0 + __DBL_EPSILON__);
    expect(nexttoward(1.0, 0.0L) == 1.0 - __DBL_EPSILON__ / 2.0);
    expect(nexttoward(-1.0, -2.0L) == -1.0 - __DBL_EPSILON__);
    expect(nexttowardf(1.0f, 2.0L) == 1.0f + __FLT_EPSILON__);
    expect(nexttowardf(-1.0f, 0.0L) == -1.0f + __FLT_EPSILON__ / 2.0f);
    expect(nexttowardl(1.0L, 2.0L) == 1.0L + __LDBL_EPSILON__);
    expect(nexttowardl(1.0L, 0.0L) == 1.0L - __LDBL_EPSILON__ / 2.0L);
    expect(nexttowardl(-1.0L, -2.0L) == -1.0L - __LDBL_EPSILON__);

#if __LDBL_MANT_DIG__ > __DBL_MANT_DIG__
    const long double above_double = 1.0L + __LDBL_EPSILON__;
    const long double below_double = 1.0L - __LDBL_EPSILON__ / 2.0L;
    expect(static_cast<double>(above_double) == 1.0);
    expect(nexttoward(1.0, above_double) == 1.0 + __DBL_EPSILON__);
    expect(nexttoward(1.0, below_double) == 1.0 - __DBL_EPSILON__ / 2.0);
#endif
#if __LDBL_MANT_DIG__ > __FLT_MANT_DIG__
    const long double above_float = 1.0L + __LDBL_EPSILON__;
    expect(static_cast<float>(above_float) == 1.0f);
    expect(nexttowardf(1.0f, above_float) == 1.0f + __FLT_EPSILON__);
    expect(nexttowardf(1.0f, 1.0L - __LDBL_EPSILON__ / 2.0L) == 1.0f - __FLT_EPSILON__ / 2.0f);
#endif

    expect(__builtin_signbit(nexttoward(0.0, -0.0L)));
    expect(__builtin_signbit(nexttowardf(0.0f, -0.0L)));
    expect(__builtin_signbit(nexttowardl(0.0L, -0.0L)));
    expect(!__builtin_signbit(nexttowardl(-0.0L, 0.0L)));
    expect(nexttoward(0.0, -1.0L) == -__DBL_DENORM_MIN__);
    expect(nexttowardf(0.0f, 1.0L) == __FLT_DENORM_MIN__);
    expect(nexttowardl(0.0L, -1.0L) == -__LDBL_DENORM_MIN__);
    expect(__builtin_signbit(nexttowardl(-__LDBL_DENORM_MIN__, 0.0L)));
    expect(nexttowardl(__LDBL_MIN__, 0.0L) == __LDBL_MIN__ - __LDBL_DENORM_MIN__);
    expect(nexttowardl(__LDBL_MAX__, inf) == inf);
    expect(nexttowardl(inf, 0.0L) == __LDBL_MAX__);
    expect(nexttowardl(-inf, 0.0L) == -__LDBL_MAX__);
    expect(nexttoward(__DBL_MAX__, inf) == dinf);
    expect(nexttowardf(finf, 0.0L) == __FLT_MAX__);
    expect(nexttoward(-dinf, 0.0L) == -__DBL_MAX__);
    expect(nexttoward(1.0, nan) != nexttoward(1.0, nan));
    expect(nexttowardf(__builtin_nanf(""), 0.0L) != nexttowardf(__builtin_nanf(""), 0.0L));
    expect(nexttowardl(nan, 1.0L) != nexttowardl(nan, 1.0L));
    errno = 0;
    expect(std::nexttoward(0.0, 1.0L) == __DBL_DENORM_MIN__);
    expect(errno == ERANGE);
    errno = 0;
    expect(std::nexttowardf(__FLT_MAX__, inf) == finf);
    expect(errno == ERANGE);
    errno = 0;
    expect(std::nexttowardl(0.0L, -1.0L) == -__LDBL_DENORM_MIN__);
    expect(errno == ERANGE);
    errno = 0;
    expect(std::nexttowardl(1.0L, 2.0L) == 1.0L + __LDBL_EPSILON__);
    expect(errno == 0);
    return failures ? 1 : 0;
}

// SPDX-License-Identifier: Apache-2.0
#include "cx/math_scale_long.hpp"
#include "cx/math_scale.hpp"

#include <cassert>
#include <limits>

namespace {
void test_double_scalbln() {
    assert(scalbln(1.5, 2) == 6.0);
    assert(scalbln(1.5, -2) == 0.375);
    assert(scalbln(1.0, static_cast<long>(__INT_MAX__) + 1L) ==
           scalbn(1.0, __INT_MAX__));

    const double positive_overflow = scalbln(1.0, static_cast<long>(__INT_MAX__) + 1L);
    assert(positive_overflow == std::numeric_limits<double>::infinity());
    const double negative_underflow = scalbln(-1.0, -static_cast<long>(__INT_MAX__) - 2L);
    assert(negative_underflow == 0.0);
    assert(__builtin_signbit(negative_underflow));

    assert(scalbln(0.0, static_cast<long>(__INT_MAX__) + 1L) == 0.0);
    assert(!__builtin_signbit(scalbln(0.0, -static_cast<long>(__INT_MAX__) - 2L)));
    const double negative_zero = scalbln(-0.0, static_cast<long>(__INT_MAX__) + 1L);
    assert(negative_zero == 0.0 && __builtin_signbit(negative_zero));

    const double infinity = std::numeric_limits<double>::infinity();
    assert(scalbln(infinity, -static_cast<long>(__INT_MAX__) - 2L) == infinity);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    assert(scalbln(nan, static_cast<long>(__INT_MAX__) + 1L) !=
           scalbln(nan, static_cast<long>(__INT_MAX__) + 1L));
}

void test_float_scalblnf() {
    assert(scalblnf(1.5f, 2) == 6.0f);
    assert(scalblnf(1.5f, -2) == 0.375f);

    const float positive_overflow = scalblnf(1.0f, static_cast<long>(__INT_MAX__) + 1L);
    assert(positive_overflow == std::numeric_limits<float>::infinity());
    const float negative_underflow = scalblnf(-1.0f, -static_cast<long>(__INT_MAX__) - 2L);
    assert(negative_underflow == 0.0f && __builtin_signbit(negative_underflow));

    const float negative_zero = scalblnf(-0.0f, static_cast<long>(__INT_MAX__) + 1L);
    assert(negative_zero == 0.0f && __builtin_signbit(negative_zero));
    const float infinity = std::numeric_limits<float>::infinity();
    assert(scalblnf(infinity, -static_cast<long>(__INT_MAX__) - 2L) == infinity);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    assert(scalblnf(nan, static_cast<long>(__INT_MAX__) + 1L) !=
           scalblnf(nan, static_cast<long>(__INT_MAX__) + 1L));
}
}

int main() {
    test_double_scalbln();
    test_float_scalblnf();
}

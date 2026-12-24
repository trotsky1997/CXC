// SPDX-License-Identifier: Apache-2.0
#include "cx/math_scale_long.hpp"
#include "cx/math_scale.hpp"

namespace {
int bounded_exponent(long exponent) noexcept {
    constexpr int maximum = __INT_MAX__;
    constexpr int minimum = -maximum - 1;
    if (exponent > static_cast<long>(maximum)) return maximum;
    if (exponent < static_cast<long>(minimum)) return minimum;
    return static_cast<int>(exponent);
}
}

extern "C" double scalbln(double value, long exponent) noexcept {
    return scalbn(value, bounded_exponent(exponent));
}

extern "C" float scalblnf(float value, long exponent) noexcept {
    return scalbnf(value, bounded_exponent(exponent));
}

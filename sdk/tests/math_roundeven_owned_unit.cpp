// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include "cx/math_binary.hpp"
#include <cassert>

namespace {
using cx::detail::math::from_bits;
using cx::detail::math::sign;
using cx::detail::math::to_bits;

void double_cases() {
    assert(roundeven(0.5) == 0.0);
    assert(roundeven(1.5) == 2.0);
    assert(roundeven(2.5) == 2.0);
    assert(roundeven(-1.5) == -2.0);
    assert(roundeven(-2.5) == -2.0);

    const double below_half = from_bits<double>(to_bits(0.5) - 1);
    const double above_half = from_bits<double>(to_bits(0.5) + 1);
    assert(to_bits(roundeven(below_half)) == 0);
    assert(roundeven(above_half) == 1.0);
    assert(roundeven(-above_half) == -1.0);

    const double negative_zero = from_bits<double>(sign<double>);
    assert(to_bits(roundeven(negative_zero)) == sign<double>);
    assert(roundeven(0x1p+52 + 0.0) == 0x1p+52);
}

void float_cases() {
    assert(roundevenf(0.5f) == 0.0f);
    assert(roundevenf(1.5f) == 2.0f);
    assert(roundevenf(2.5f) == 2.0f);
    assert(roundevenf(-1.5f) == -2.0f);
    assert(roundevenf(-2.5f) == -2.0f);

    const float below_half = from_bits<float>(to_bits(0.5f) - 1);
    const float above_half = from_bits<float>(to_bits(0.5f) + 1);
    assert(to_bits(roundevenf(below_half)) == 0);
    assert(roundevenf(above_half) == 1.0f);
    assert(roundevenf(-above_half) == -1.0f);

    const float negative_zero = from_bits<float>(sign<float>);
    assert(to_bits(roundevenf(negative_zero)) == sign<float>);
    assert(roundevenf(0x1p+23f) == 0x1p+23f);
}
}

int main() {
    double_cases();
    float_cases();
}

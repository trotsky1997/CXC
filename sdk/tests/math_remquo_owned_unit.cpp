// SPDX-License-Identifier: Apache-2.0
#include "cx/math_remquo.hpp"
#include "cx/math_binary.hpp"
#include <cassert>

namespace {
using cx::detail::math::from_bits;
using cx::detail::math::sign;
using cx::detail::math::to_bits;

void double_cases() {
    int q = 99;
    assert(remquo(7.0, 2.0, &q) == -1.0);
    assert(q == 4);

    assert(remquo(5.0, 2.0, &q) == 1.0);
    assert(q == 2);

    assert(remquo(3.0, 2.0, &q) == -1.0);
    assert(q == 2);

    assert(remquo(-7.0, 2.0, &q) == 1.0);
    assert(q == -4);

    assert(remquo(1.0, 0x1p-1074, &q) == 0.0);
    assert(q == 0); // low seven quotient bits of 2^1074

    const double negative_zero = from_bits<double>(sign<double>);
    assert(to_bits(remquo(negative_zero, 3.0, &q)) == sign<double>);
    assert(q == 0);
}

void float_cases() {
    int q = 0;
    assert(remquof(7.0f, 2.0f, &q) == -1.0f);
    assert(q == 4);

    assert(remquof(-5.0f, 2.0f, &q) == -1.0f);
    assert(q == -2);

    assert(remquof(0x1p+100f, 3.0f, &q) == -1.0f);
    assert(q == 0); // the quotient is 2^100 / 3, modulo 128 equals 0
}
}

int main() {
    double_cases();
    float_cases();
}

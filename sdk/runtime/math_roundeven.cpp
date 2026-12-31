// SPDX-License-Identifier: Apache-2.0
#include "cx/math_roundeven.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH

namespace {
using namespace cx::detail::math;

template<class T> T round_to_even(T value) noexcept {
    using B = bits_t<T>;
    constexpr unsigned fraction = binary<T>::fraction;
    const B bits = to_bits(value);
    const B magnitude = bits & ~sign<T>;
    const B exponent_field = magnitude >> fraction;
    const B maximum_exponent = infinity<T> >> fraction;

    // Leave infinities and NaNs, including their payloads and signs, intact.
    if (exponent_field == maximum_exponent) return value;

    const int exponent = exponent_field ? int(exponent_field) - binary<T>::bias
                                        : 1 - binary<T>::bias;
    if (exponent < 0) {
        // Magnitudes below one half round to signed zero. At exactly one half,
        // zero is the even integer.
        if (exponent < -1 || magnitude == (B(binary<T>::bias - 1) << fraction))
            return from_bits<T>(bits & sign<T>);
        return from_bits<T>((bits & sign<T>) | (B(binary<T>::bias) << fraction));
    }

    // Every representable value at this magnitude is already integral.
    if (unsigned(exponent) >= fraction) return value;

    const unsigned discarded = fraction - unsigned(exponent);
    const B mask = (B(1) << discarded) - 1;
    const B fraction_part = magnitude & mask;
    const B integral = magnitude & ~mask;
    const B halfway = B(1) << (discarded - 1);

    B rounded = integral;
    if (fraction_part > halfway ||
        (fraction_part == halfway && ((integral >> discarded) & 1)))
        rounded += B(1) << discarded;

    return from_bits<T>((bits & sign<T>) | rounded);
}
} // namespace

extern "C" double roundeven(double value) noexcept {
    return round_to_even(value);
}

extern "C" float roundevenf(float value) noexcept {
    return round_to_even(value);
}

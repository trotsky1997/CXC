// SPDX-License-Identifier: Apache-2.0
#include "cx/math_nexttoward.hpp"
#include "cx/math_next.hpp"
#include "cx/errno.hpp"

namespace {
constexpr long double infinity = __builtin_huge_vall();
constexpr long double minimum = __LDBL_MIN__;
constexpr long double smallest = __LDBL_DENORM_MIN__;

long double step_long(long double value, long double direction) noexcept {
    if (value != value || direction != direction) return value + direction;
    if (value == direction) return direction;

    const bool negative = __builtin_copysignl(1.0L, value) < 0.0L;
    const long double magnitude = negative ? -value : value;
    const bool increase = (value < direction) != negative;
    long double result;
    if (magnitude == 0.0L) {
        result = __builtin_copysignl(smallest, direction);
    } else if (magnitude == infinity) {
        result = negative ? -__LDBL_MAX__ : __LDBL_MAX__;
    } else {
        long double spacing = smallest;
        if (magnitude >= minimum) {
            long double normalized = magnitude;
            int exponent = 0;
            while (normalized >= 2.0L) {
                normalized *= 0.5L;
                ++exponent;
            }
            while (normalized < 1.0L) {
                normalized *= 2.0L;
                --exponent;
            }
            int shift = exponent - (__LDBL_MANT_DIG__ - 1);
            if (!increase && normalized == 1.0L && magnitude > minimum)
                --shift;
            spacing = 1.0L;
            while (shift < 0) {
                spacing *= 0.5L;
                ++shift;
            }
            while (shift > 0) {
                spacing *= 2.0L;
                --shift;
            }
        }
        const long double next = increase ? magnitude + spacing : magnitude - spacing;
        result = __builtin_copysignl(next, value);
    }
    const long double absolute = __builtin_copysignl(result, 1.0L);
    if (absolute == infinity || absolute < minimum)
        *cx_errno_location() = CX_ERANGE;
    return result;
}
}

extern "C" double nexttoward(double value, long double direction) noexcept {
    if (value != value || direction != direction)
        return value + static_cast<double>(direction);
    const long double wide = static_cast<long double>(value);
    if (wide == direction) return static_cast<double>(direction);
    return nextafter(value, wide < direction ? __builtin_huge_val() : -__builtin_huge_val());
}

extern "C" float nexttowardf(float value, long double direction) noexcept {
    if (value != value || direction != direction)
        return value + static_cast<float>(direction);
    const long double wide = static_cast<long double>(value);
    if (wide == direction) return static_cast<float>(direction);
    return nextafterf(value, wide < direction ? __builtin_huge_valf() : -__builtin_huge_valf());
}

extern "C" long double nexttowardl(long double value, long double direction) noexcept {
    return step_long(value, direction);
}

// SPDX-License-Identifier: Apache-2.0
#include "cx/math_next.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
constexpr int integer_max = __INT_MAX__;
constexpr int ilogb_special = -__INT_MAX__ - 1;
template<class T> T next(T value, T direction) noexcept {
    using U = bits_t<T>;
    const U x = to_bits(value), y = to_bits(direction);
    const U ax = x & ~sign<T>, ay = y & ~sign<T>;
    if (is_nan<T>(ax)) return quiet_nan<T>(x);
    if (is_nan<T>(ay)) return quiet_nan<T>(y);
    if (value == direction) return direction;
    U result;
    if (!ax) result = (y & sign<T>) | 1;
    else {
        result = x;
        if ((value < direction) == !(x & sign<T>)) ++result;
        else --result;
    }
    const U magnitude = result & ~sign<T>;
    if (magnitude == infinity<T> || magnitude < hidden<T>)
        *cx_errno_location() = CX_ERANGE;
    return from_bits<T>(result);
}
template<class T> int integer_log(T value) noexcept {
    const auto magnitude = to_bits(value) & ~sign<T>;
    if (!magnitude || magnitude >= infinity<T>) {
        *cx_errno_location() = CX_EDOM;
        return magnitude == infinity<T> ? integer_max : ilogb_special;
    }
    bits_t<T> significand;
    int exponent;
    normalize<T>(magnitude, significand, exponent);
    return exponent;
}
template<class T> T real_log(T value) noexcept {
    const auto raw = to_bits(value), magnitude = raw & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (!magnitude) {
        *cx_errno_location() = CX_ERANGE;
        return from_bits<T>(sign<T> | infinity<T>);
    }
    if (magnitude == infinity<T>) return from_bits<T>(infinity<T>);
    return static_cast<T>(integer_log(value));
}
}
extern "C" double nextafter(double value, double direction) noexcept { return next(value, direction); }
extern "C" float nextafterf(float value, float direction) noexcept { return next(value, direction); }
extern "C" double logb(double value) noexcept { return real_log(value); }
extern "C" float logbf(float value) noexcept { return real_log(value); }

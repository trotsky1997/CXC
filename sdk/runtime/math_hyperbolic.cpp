// SPDX-License-Identifier: Apache-2.0
#include "cx/math_hyperbolic.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/math_exp.hpp"
#include "cx/math_near_zero.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;

template<class T> T exponential(T x) noexcept {
    if constexpr (sizeof(T) == sizeof(float)) return ::expf(x);
    else return ::exp(x);
}
template<class T> T exponential_minus_one(T x) noexcept {
    if constexpr (sizeof(T) == sizeof(float)) return ::expm1f(x);
    else return ::expm1(x);
}
template<class T> T signed_result(T x, bits_t<T> sign_bit) noexcept {
    return from_bits<T>(to_bits(x) | sign_bit);
}
template<class T> T overflow() noexcept {
    *cx_errno_location() = CX_ERANGE;
    return from_bits<T>(infinity<T>);
}

// The half-exponent remains representable even when exp(x) would overflow.
// Multiply in this order so the factor of one half is applied before squaring.
template<class T> T large_hyperbolic(T a) noexcept {
    constexpr T upper_guard = sizeof(T) == sizeof(float) ? T(90) : T(711);
    if (a > upper_guard) return overflow<T>();
    const T t = exponential(T(0.5) * a);
    const T result = (T(0.5) * t) * t;
    if ((to_bits(result) & ~sign<T>) == infinity<T>)
        *cx_errno_location() = CX_ERANGE;
    return result;
}

template<class T> T hyperbolic_sine(T x) noexcept {
    const auto raw = to_bits(x);
    const auto mag = raw & ~sign<T>;
    const auto negative = raw & sign<T>;
    if (is_nan<T>(mag)) return quiet_nan<T>(raw);
    if (mag == infinity<T> || !mag) return x;
    const T a = from_bits<T>(mag);
    constexpr T tiny = sizeof(T) == sizeof(float) ? T(0x1p-12) : T(0x1p-28);
    constexpr T large = sizeof(T) == sizeof(float) ? T(10) : T(22);
    if (a < tiny) return x;
    T result;
    if (a >= large) result = large_hyperbolic(a);
    else {
        const T t = exponential_minus_one(a);
        // sinh(a) = (t + t/(1+t))/2, t = expm1(a).
        result = T(0.5) * (t + t / (T(1) + t));
    }
    return signed_result(result, negative);
}

template<class T> T hyperbolic_cosine(T x) noexcept {
    const auto raw = to_bits(x);
    const auto mag = raw & ~sign<T>;
    if (is_nan<T>(mag)) return quiet_nan<T>(raw);
    if (mag == infinity<T>) return from_bits<T>(infinity<T>);
    const T a = from_bits<T>(mag);
    constexpr T tiny = sizeof(T) == sizeof(float) ? T(0x1p-12) : T(0x1p-28);
    constexpr T large = sizeof(T) == sizeof(float) ? T(10) : T(22);
    if (a < tiny) return T(1);
    if (a >= large) return large_hyperbolic(a);
    const T t = exponential_minus_one(a);
    // cosh(a) = 1 + t*t / (2*(1+t)).
    return T(1) + (T(0.5) * t) * (t / (T(1) + t));
}

template<class T> T hyperbolic_tangent(T x) noexcept {
    const auto raw = to_bits(x);
    const auto mag = raw & ~sign<T>;
    const auto negative = raw & sign<T>;
    if (is_nan<T>(mag)) return quiet_nan<T>(raw);
    if (!mag) return x;
    constexpr T tiny = sizeof(T) == sizeof(float) ? T(0x1p-12) : T(0x1p-28);
    constexpr T saturated = sizeof(T) == sizeof(float) ? T(10) : T(20);
    const T a = from_bits<T>(mag);
    if (a < tiny) return x;
    if (a >= saturated) return signed_result(T(1), negative);
    // tanh(a) = -expm1(-2*a) / (2 + expm1(-2*a)).
    const T t = exponential_minus_one(T(-2) * a);
    return signed_result((-t) / (T(2) + t), negative);
}
}

extern "C" double sinh(double x) noexcept { return hyperbolic_sine(x); }
extern "C" float sinhf(float x) noexcept { return hyperbolic_sine(x); }
extern "C" double cosh(double x) noexcept { return hyperbolic_cosine(x); }
extern "C" float coshf(float x) noexcept { return hyperbolic_cosine(x); }
extern "C" double tanh(double x) noexcept { return hyperbolic_tangent(x); }
extern "C" float tanhf(float x) noexcept { return hyperbolic_tangent(x); }

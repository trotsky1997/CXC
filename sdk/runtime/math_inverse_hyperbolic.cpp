// SPDX-License-Identifier: Apache-2.0
#include "cx/math_inverse_hyperbolic.hpp"
#include "cx/math_binary.hpp"
#include "cx/math_log.hpp"
#include "cx/math_near_zero.hpp"
#include "cx/math_sqrt.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;

template<class T> struct operations;
template<> struct operations<double> {
    static double ln(double x) noexcept { return ::log(x); }
    static double ln1p(double x) noexcept { return ::log1p(x); }
    static double root(double x) noexcept { return ::sqrt(x); }
    static constexpr double tiny = 0x1p-28;
    static constexpr double large = 0x1p28;
    static constexpr double ln2 = 0.69314718055994530942;
};
template<> struct operations<float> {
    static float ln(float x) noexcept { return ::logf(x); }
    static float ln1p(float x) noexcept { return ::log1pf(x); }
    static float root(float x) noexcept { return ::sqrtf(x); }
    static constexpr float tiny = 0x1p-12f;
    static constexpr float large = 0x1p12f;
    static constexpr float ln2 = 0.69314718055994530942f;
};

template<class T> T signed_result(T value, bits_t<T> sign_bits) noexcept {
    return from_bits<T>(to_bits(value) | sign_bits);
}

template<class T> T domain_error() noexcept {
    *cx_errno_location() = CX_EDOM;
    return quiet_nan<T>();
}

template<class T> T inverse_sinh(T value) noexcept {
    using op = operations<T>;
    const auto bits = to_bits(value);
    const auto magnitude = bits & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(bits);
    if (magnitude == infinity<T>) return value;
    const T x = from_bits<T>(magnitude);
    if (x < op::tiny) return value;
    T result;
    if (x > op::large) {
        result = op::ln(x) + op::ln2;
    } else if (x > T(2)) {
        result = op::ln(T(2) * x + T(1) / (op::root(x * x + T(1)) + x));
    } else {
        const T square = x * x;
        result = op::ln1p(x + square / (T(1) + op::root(T(1) + square)));
    }
    return signed_result(result, bits & sign<T>);
}

template<class T> T inverse_cosh(T value) noexcept {
    using op = operations<T>;
    const auto bits = to_bits(value);
    const auto magnitude = bits & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(bits);
    if ((bits & sign<T>) || value < T(1)) return domain_error<T>();
    if (magnitude == infinity<T>) return value;
    if (value == T(1)) return T(0);
    if (value > op::large) return op::ln(value) + op::ln2;
    if (value > T(2)) {
        const T root = op::root(value * value - T(1));
        return op::ln(T(2) * value - T(1) / (value + root));
    }
    const T delta = value - T(1);
    return op::ln1p(delta + op::root(T(2) * delta + delta * delta));
}

template<class T> T inverse_tanh(T value) noexcept {
    using op = operations<T>;
    const auto bits = to_bits(value);
    const auto magnitude = bits & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(bits);
    const T x = from_bits<T>(magnitude);
    if (x > T(1)) return domain_error<T>();
    if (x == T(1)) {
        *cx_errno_location() = CX_ERANGE;
        return from_bits<T>(infinity<T> | (bits & sign<T>));
    }
    if (x < op::tiny) return value;
    T argument;
    if (x < T(0.5))
        argument = T(2) * x + (T(2) * x * x) / (T(1) - x);
    else
        argument = (T(2) * x) / (T(1) - x);
    return signed_result(T(0.5) * op::ln1p(argument), bits & sign<T>);
}
}

extern "C" double asinh(double value) noexcept { return inverse_sinh(value); }
extern "C" float asinhf(float value) noexcept { return inverse_sinh(value); }
extern "C" double acosh(double value) noexcept { return inverse_cosh(value); }
extern "C" float acoshf(float value) noexcept { return inverse_cosh(value); }
extern "C" double atanh(double value) noexcept { return inverse_tanh(value); }
extern "C" float atanhf(float value) noexcept { return inverse_tanh(value); }

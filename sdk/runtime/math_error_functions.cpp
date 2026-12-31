// SPDX-License-Identifier: Apache-2.0
#include "cx/math_error_functions.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/math_exp.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;
constexpr double two_over_sqrt_pi = 1.12837916709551257390;
constexpr double inv_sqrt_pi = 0.56418958354775628695;

// Integral of exp(-t*t), expanded at zero. Used only for 0 <= x < 1.
double erf_small(double x) noexcept {
    const double z = x * x;
    double term = 1.0;
    double sum = 1.0;
    for (int n = 1; n <= 24; ++n) {
        term *= -z / static_cast<double>(n);
        sum += term / static_cast<double>(2 * n + 1);
    }
    return x * (two_over_sqrt_pi * sum);
}

// Upper incomplete gamma continued fraction with a = 1/2.
// Modified Lentz iteration computes h in Q(a,z) = exp(-z)*z^a*h/Gamma(a).
// For x >= 1, z >= 1 and all denominators stay well away from zero.
double erfc_tail(double x) noexcept {
    const double z = x * x;
    double b = z + 0.5;
    double c = 1.0e30;
    double d = 1.0 / b;
    double h = d;
    for (int n = 1; n <= 256; ++n) {
        const double a = -static_cast<double>(n) * (static_cast<double>(n) - 0.5);
        b += 2.0;
        d = 1.0 / (b + a * d);
        c = b + a / c;
        const double delta = c * d;
        h *= delta;
        if (delta >= 1.0 - 4.0e-16 && delta <= 1.0 + 4.0e-16) break;
    }

    // Split x so hi*hi is exact in binary64. Recover the low part of
    // x*x before exponentiation. Halving the exponent avoids premature
    // underflow while the final multiplication produces the tiny tail.
    const double hi = from_bits<double>(to_bits(x) & ~((u64(1) << 27) - 1));
    const double correction = (x - hi) * (x + hi);
    const double e = ::exp(-0.5 * (hi * hi));
    const double factor = (x * inv_sqrt_pi * h) * ::exp(-correction);
    return (e * factor) * e;
}

template<class T> T evaluate(T value, bool complement) noexcept {
    const auto raw = to_bits(value);
    const auto magnitude = raw & ~sign<T>;
    const bool negative = (raw & sign<T>) != 0;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (magnitude == infinity<T>) {
        if (complement) return negative ? T(2) : T(0);
        return negative ? T(-1) : T(1);
    }
    if (!magnitude) return complement ? T(1) : value;

    const double x = static_cast<double>(from_bits<T>(magnitude));
    double result;
    if (x < 1.0) {
        const double small = erf_small(x);
        result = complement ? (negative ? 1.0 + small : 1.0 - small)
                            : (negative ? -small : small);
    } else {
        // erfc(28) is below half of the least binary64 subnormal.
        const double tail = x >= 28.0 ? 0.0 : erfc_tail(x);
        result = complement ? (negative ? 2.0 - tail : tail)
                            : (negative ? tail - 1.0 : 1.0 - tail);
    }
    const T rounded = static_cast<T>(result);
    const auto out_magnitude = to_bits(rounded) & ~sign<T>;
    // Report underflow for finite nonzero inputs whose result is tiny.
    if (out_magnitude < hidden<T>) *cx_errno_location() = CX_ERANGE;
    return rounded;
}
}

extern "C" double erf(double value) noexcept { return evaluate(value, false); }
extern "C" float erff(float value) noexcept { return evaluate(value, false); }
extern "C" double erfc(double value) noexcept { return evaluate(value, true); }
extern "C" float erfcf(float value) noexcept { return evaluate(value, true); }

// SPDX-License-Identifier: Apache-2.0
#include "cx/math_near_zero.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/math_scale.hpp"
#include "cx/math_log.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;
constexpr double ln2_high = 0x1.62e42fee00000p-1;
constexpr double ln2_low = 1.90821492927058770002e-10;
constexpr double inverse_ln2 = 1.44269504088896340736;

// Evaluate exp(r)-1 directly, with |r| <= ln(2)/2.
double expm1_reduced(double r) noexcept {
    double sum = r, term = r;
    for (int n = 2; n <= 20; ++n) {
        term *= r / static_cast<double>(n);
        sum += term;
    }
    return sum;
}

double expm1_kernel(double value) noexcept {
    if (value < -40.0) return -1.0;
    if (value > 710.0) return from_bits<double>(infinity<double>);
    const double scaled = value * inverse_ln2;
    const int n = static_cast<int>(scaled + (scaled < 0.0 ? -0.5 : 0.5));
    const double r = (value - n * ln2_high) - n * ln2_low;
    const double local = expm1_reduced(r);
    if (n == 0) return local;
    return ::scalbn(1.0 + local, n) - 1.0;
}

double log1p_kernel(double value) noexcept {
    if (value >= -0.5 && value <= 0.5) {
        // log(1+x) = 2 atanh(x/(2+x)); avoid rounding 1+x.
        const double z = value / (2.0 + value);
        const double squared = z * z;
        double sum = z, term = z;
        for (int n = 3; n <= 43; n += 2) {
            term *= squared;
            sum += term / static_cast<double>(n);
        }
        return 2.0 * sum;
    }
    const double u = 1.0 + value;
    // Recover the rounding error in the addition where it matters.
    const double correction = value < 0x1p53 ? (value - (u - 1.0)) / u : 0.0;
    return ::log(u) + correction;
}

template<class T> T exponential_minus_one(T value) noexcept {
    const auto raw = to_bits(value), magnitude = raw & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (magnitude == infinity<T>) return raw & sign<T> ? T(-1) : value;
    // Preserve signed zero and values whose quadratic correction rounds away.
    if (static_cast<double>(value) > -0x1p-54 &&
        static_cast<double>(value) < 0x1p-54) return value;
    const T result = static_cast<T>(expm1_kernel(static_cast<double>(value)));
    if ((to_bits(result) & ~sign<T>) == infinity<T>)
        *cx_errno_location() = CX_ERANGE;
    return result;
}

template<class T> T logarithm_one_plus(T value) noexcept {
    const auto raw = to_bits(value), magnitude = raw & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (!magnitude) return value;
    if (value == T(-1)) {
        *cx_errno_location() = CX_ERANGE;
        return from_bits<T>(sign<T> | infinity<T>);
    }
    if (value < T(-1)) {
        *cx_errno_location() = CX_EDOM;
        return quiet_nan<T>();
    }
    if (magnitude == infinity<T>) return value;
    if (static_cast<double>(value) > -0x1p-54 &&
        static_cast<double>(value) < 0x1p-54) return value;
    return static_cast<T>(log1p_kernel(static_cast<double>(value)));
}
}

extern "C" double expm1(double value) noexcept { return exponential_minus_one(value); }
extern "C" float expm1f(float value) noexcept { return exponential_minus_one(value); }
extern "C" double log1p(double value) noexcept { return logarithm_one_plus(value); }
extern "C" float log1pf(float value) noexcept { return logarithm_one_plus(value); }

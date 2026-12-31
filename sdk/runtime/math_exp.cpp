// SPDX-License-Identifier: Apache-2.0
#include "cx/math_exp.hpp"
#include "cx/math_scale.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
constexpr double ln2_high = 0x1.62e42fee00000p-1;
constexpr double ln2_low = 1.90821492927058770002e-10;
constexpr double inverse_ln2 = 1.44269504088896340736;
double series(double r) noexcept {
    // |r| <= log(2)/2. Degree 20; the omitted real series is below 1e-28.
    double sum = 1.0, term = 1.0;
    for (int n = 1; n <= 20; ++n) {
        term *= r / static_cast<double>(n);
        sum += term;
    }
    return sum;
}
double kernel(double value, bool base_two) noexcept {
    if (base_two) {
        if (value > 1024.0) return from_bits<double>(infinity<double>);
        if (value < -1075.0) return 0.0;
        const int n = static_cast<int>(value + (value < 0.0 ? -0.5 : 0.5));
        const double fraction = value - static_cast<double>(n);
        const double r = fraction * ln2_high + fraction * ln2_low;
        return ::scalbn(series(r), n);
    }
    if (value > 710.0) return from_bits<double>(infinity<double>);
    if (value < -746.0) return 0.0;
    const double nearest = value * inverse_ln2;
    const int n = static_cast<int>(nearest + (nearest < 0.0 ? -0.5 : 0.5));
    const double r = (value - n * ln2_high) - n * ln2_low;
    return ::scalbn(series(r), n);
}
template<class T> T exponential(T value, bool base_two) noexcept {
    const auto raw = to_bits(value), magnitude = raw & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (magnitude == infinity<T>)
        return raw & sign<T> ? T(0) : value;
    const T result = static_cast<T>(kernel(static_cast<double>(value), base_two));
    const auto encoded = to_bits(result);
    if (encoded == infinity<T> || encoded < hidden<T>)
        *cx_errno_location() = CX_ERANGE;
    return result;
}
}
extern "C" double exp(double value) noexcept { return exponential(value, false); }
extern "C" float expf(float value) noexcept { return exponential(value, false); }
extern "C" double exp2(double value) noexcept { return exponential(value, true); }
extern "C" float exp2f(float value) noexcept { return exponential(value, true); }

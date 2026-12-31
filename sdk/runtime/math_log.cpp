// SPDX-License-Identifier: Apache-2.0
#include "cx/math_log.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
constexpr double ln2_high = 0x1.62e42fee00000p-1;
constexpr double ln2_low = 1.90821492927058770002e-10;
constexpr double inverse_ln2 = 1.44269504088896340736;
double positive_log(double value, bool base_two) noexcept {
    u64 significand;
    int exponent;
    normalize<double>(to_bits(value), significand, exponent);
    double reduced = from_bits<double>((u64(binary<double>::bias) << 52) |
                                        (significand & fraction_mask<double>));
    if (reduced > 1.41421356237309504880) { reduced *= 0.5; ++exponent; }
    // reduced in [sqrt(1/2),sqrt(2)], |z| <= 0.171573.
    const double z = (reduced - 1.0) / (reduced + 1.0);
    const double squared = z * z;
    double sum = z, term = z;
    for (int n = 3; n <= 43; n += 2) {
        term *= squared;
        sum += term / static_cast<double>(n);
    }
    const double local = 2.0 * sum;
    if (base_two) return static_cast<double>(exponent) + local * inverse_ln2;
    return exponent * ln2_high + (local + exponent * ln2_low);
}
template<class T> T logarithm(T value, bool base_two) noexcept {
    const auto raw = to_bits(value), magnitude = raw & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (!magnitude) {
        *cx_errno_location() = CX_ERANGE;
        return from_bits<T>(sign<T> | infinity<T>);
    }
    if (raw & sign<T>) {
        *cx_errno_location() = CX_EDOM;
        return quiet_nan<T>();
    }
    if (magnitude == infinity<T>) return value;
    return static_cast<T>(positive_log(static_cast<double>(value), base_two));
}
}
extern "C" double log(double value) noexcept { return logarithm(value, false); }
extern "C" float logf(float value) noexcept { return logarithm(value, false); }
extern "C" double log2(double value) noexcept { return logarithm(value, true); }
extern "C" float log2f(float value) noexcept { return logarithm(value, true); }

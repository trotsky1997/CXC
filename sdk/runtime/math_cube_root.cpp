// SPDX-License-Identifier: Apache-2.0
#include "cx/math_cube_root.hpp"
#include "cx/math_binary.hpp"

namespace {
using namespace cx::detail::math;

// cbrt(1.5 * 2^r) for r in {0, 1, 2}.
constexpr double kCbrtScale[3] = {
    1.1447142425533319,
    1.4422495703074083,
    1.8171205928321397,
};

template<class T> T cube_root(T value) noexcept {
    using U = bits_t<T>;
    const U raw = to_bits(value);
    const U sign_bit = raw & sign<T>;
    const U magnitude = raw & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (!magnitude || magnitude == infinity<T>) return value;

    U significand;
    int exponent;
    normalize<T>(magnitude, significand, exponent);

    // Split exponent = 3 * q + r with r in {0, 1, 2} so |value| = s * 2^(3q) and s in [1, 8).
    int q = exponent / 3;
    int r = exponent % 3;
    if (r < 0) {
        r += 3;
        --q;
    }

    const U mantissa_bits = significand & fraction_mask<T>;
    const double m = static_cast<double>(from_bits<T>(
        (U(binary<T>::bias) << binary<T>::fraction) | mantissa_bits));
    const double s = static_cast<double>(from_bits<T>(
        (U(r + binary<T>::bias) << binary<T>::fraction) | mantissa_bits));

    // Degree-4 Taylor expansion of (1 + u)^(1/3) around m = 1.5, u in [-1/3, 1/3).
    const double u = (m - 1.5) * (2.0 / 3.0);
    const double poly =
        1.0 + u * ((1.0 / 3.0) + u * ((-1.0 / 9.0) + u * ((5.0 / 81.0) - u * (10.0 / 243.0))));
    double y = kCbrtScale[r] * poly;

    // Residual Newton refinement for y^3 - s converges quadratically and
    // preserves exact binary cube roots.
    for (int i = 0; i < 4; ++i) {
        y += (s / (y * y) - y) / 3.0;
    }

    const U y_bits = to_bits(static_cast<T>(y));
    const int result_exp = int(y_bits >> binary<T>::fraction) + q;
    return from_bits<T>(sign_bit | (U(result_exp) << binary<T>::fraction) |
                        (y_bits & fraction_mask<T>));
}
}

extern "C" double cbrt(double value) noexcept { return cube_root(value); }
extern "C" float cbrtf(float value) noexcept { return cube_root(value); }

// SPDX-License-Identifier: Apache-2.0
#include "cx/math_log10.hpp"
#include "cx/math_log.hpp"
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;

// These integer powers of ten are exactly representable in binary64.
constexpr double powers_of_ten[] = {
    1.0, 10.0, 100.0, 1000.0, 10000.0, 100000.0,
    1000000.0, 10000000.0, 100000000.0, 1000000000.0,
    10000000000.0, 100000000000.0, 1000000000000.0,
    10000000000000.0, 100000000000000.0, 1000000000000000.0,
    10000000000000000.0, 100000000000000000.0,
    1000000000000000000.0, 10000000000000000000.0,
    100000000000000000000.0, 1000000000000000000000.0,
    10000000000000000000000.0
};
constexpr double inverse_ln10 = 0.43429448190325182765;

template<class T> T decimal_log(T value) noexcept {
    const auto raw = to_bits(value);
    const auto magnitude = raw & ~sign<T>;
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

    const double wide = static_cast<double>(value);
    // Compare in binary64 so rounded binary32 constants cannot cause
    // non-powers of ten to be mistaken for exact powers.
    for (unsigned n = 0; n < sizeof(powers_of_ten) / sizeof(powers_of_ten[0]); ++n) {
        if (wide == powers_of_ten[n]) return static_cast<T>(n);
    }
    // The real logarithm handles subnormals and values near one directly.
    return static_cast<T>(::log(wide) * inverse_ln10);
}
}

extern "C" double log10(double value) noexcept { return decimal_log(value); }
extern "C" float log10f(float value) noexcept { return decimal_log(value); }

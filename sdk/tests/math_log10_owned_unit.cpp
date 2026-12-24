// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;
int failures = 0;
void check(bool condition) noexcept { if (!condition) ++failures; }

template<class T> bool nan_value(T value) noexcept {
    return is_nan<T>(to_bits(value) & ~sign<T>);
}
template<class T> void close_to(T actual, T expected, T tolerance) noexcept {
    const T difference = actual - expected;
    check(difference >= -tolerance && difference <= tolerance);
}
}

int main() {
    check(to_bits(::log10(1.0)) == 0);
    check(to_bits(::log10f(1.0f)) == 0);
    constexpr double powers[] = {
        1.0, 10.0, 100.0, 1000.0, 10000.0, 100000.0,
        1000000.0, 10000000.0, 100000000.0, 1000000000.0,
        10000000000.0, 100000000000.0, 1000000000000.0,
        10000000000000.0, 100000000000000.0, 1000000000000000.0,
        10000000000000000.0, 100000000000000000.0,
        1000000000000000000.0, 10000000000000000000.0,
        100000000000000000000.0, 1000000000000000000000.0,
        10000000000000000000000.0
    };
    for (unsigned n = 0; n < sizeof(powers) / sizeof(powers[0]); ++n) {
        check(::log10(powers[n]) == static_cast<double>(n));
        const float f = static_cast<float>(powers[n]);
        if (static_cast<double>(f) == powers[n])
            check(::log10f(f) == static_cast<float>(n));
    }

    close_to(::log10(0.1), -1.0, 2e-15);
    close_to(::log10(0.01), -2.0, 2e-15);
    close_to(::log10(0.5), -0.3010299956639811952, 1e-15);
    close_to(::log10(2.0), 0.3010299956639811952, 1e-15);
    close_to(::log10(2.5), 0.3979400086720376096, 1e-15);
    close_to(::log10(0.75), -0.1249387366082999531, 1e-15);
    close_to(::log10f(0.1f), -1.0f, 2e-7f);
    close_to(::log10f(0.5f), -0.3010299956639812f, 5e-8f);
    close_to(::log10f(2.5f), 0.3979400086720376f, 5e-8f);
    // Adjacent representable values around one exercise cancellation.
    close_to(::log10(1.0 + 0x1p-52), 9.64327466553287e-17, 3e-32);
    close_to(::log10(1.0 - 0x1p-53), -4.82163733276644e-17, 2e-32);
    close_to(::log10f(1.0f + 0x1p-23f), 5.1771935e-8f, 1e-14f);
    close_to(::log10(from_bits<double>(1)), -323.3062153431158, 2e-12);
    close_to(::log10f(from_bits<float>(1)), -44.8534693539332f, 5e-6f);

    const double inf = from_bits<double>(infinity<double>);
    const float inff = from_bits<float>(infinity<float>);
    *cx_errno_location() = CX_EIO;
    check(::log10(inf) == inf);
    check(::log10f(inff) == inff);
    check(nan_value(::log10(quiet_nan<double>())));
    check(nan_value(::log10f(quiet_nan<float>())));
    check(::log10(1.0) == 0.0);
    check(*cx_errno_location() == CX_EIO);

    *cx_errno_location() = 0;
    check(::log10(0.0) == -inf);
    check(*cx_errno_location() == CX_ERANGE);
    *cx_errno_location() = 0;
    check(::log10(from_bits<double>(sign<double>)) == -inf);
    check(*cx_errno_location() == CX_ERANGE);
    *cx_errno_location() = 0;
    check(::log10f(from_bits<float>(sign<float>)) == -inff);
    check(*cx_errno_location() == CX_ERANGE);
    *cx_errno_location() = 0;
    check(nan_value(::log10(-1.0)));
    check(*cx_errno_location() == CX_EDOM);
    *cx_errno_location() = 0;
    check(nan_value(::log10f(-inff)));
    check(*cx_errno_location() == CX_EDOM);
    return failures ? 1 : 0;
}

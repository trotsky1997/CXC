// SPDX-License-Identifier: Apache-2.0
#include "cx/math_near_zero.hpp"
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;
int failures = 0;
void check(bool condition) noexcept { if (!condition) ++failures; }

template<class T> void close_to(T actual, T expected, T tolerance) noexcept {
    const T difference = actual - expected;
    check(difference >= -tolerance && difference <= tolerance);
}

template<class T> bool nan_value(T value) noexcept {
    return is_nan<T>(to_bits(value) & ~sign<T>);
}
}

int main() {
    const double negative_zero = from_bits<double>(sign<double>);
    const float negative_zerof = from_bits<float>(sign<float>);
    check(to_bits(::expm1(negative_zero)) == sign<double>);
    check(to_bits(::log1p(negative_zero)) == sign<double>);
    check(to_bits(::expm1f(negative_zerof)) == sign<float>);
    check(to_bits(::log1pf(negative_zerof)) == sign<float>);
    check(to_bits(::expm1(0.0)) == 0);
    check(to_bits(::log1p(0.0)) == 0);
    check(to_bits(::expm1f(0.0f)) == 0);
    check(to_bits(::log1pf(0.0f)) == 0);

    const double tiny = 0x1p-60;
    check(::expm1(tiny) == tiny);
    check(::expm1(-tiny) == -tiny);
    check(::log1p(tiny) == tiny);
    check(::log1p(-tiny) == -tiny);
    check(::expm1f(0x1p-30f) == 0x1p-30f);
    check(::log1pf(-0x1p-30f) == -0x1p-30f);
    close_to(::expm1(1e-8), 1.0000000050000000167e-8, 1e-23);
    close_to(::log1p(-1e-8), -1.0000000050000000333e-8, 1e-23);
    close_to(::expm1f(1e-4f), 1.0000500016667083e-4f, 2e-11f);
    close_to(::log1pf(-1e-4f), -1.0000500033335834e-4f, 2e-11f);

    close_to(::expm1(1.0), 1.7182818284590452354, 2e-15);
    close_to(::expm1(-1.0), -0.6321205588285576784, 1e-15);
    close_to(::log1p(1.0), 0.6931471805599453094, 1e-15);
    close_to(::log1p(-0.5), -0.6931471805599453094, 1e-15);
    close_to(::expm1f(1.0f), 1.7182818284590452f, 3e-7f);
    close_to(::log1pf(1.0f), 0.6931471805599453f, 1e-7f);
    close_to(::log1p(0x1p100), 69.31471805599453094, 2e-13);
    close_to(::log1p(-1.0 + 0x1p-53), -36.7368005696771014, 1e-13);
    check(::expm1(-1000.0) == -1.0);
    check(::expm1f(-1000.0f) == -1.0f);

    const double inf = from_bits<double>(infinity<double>);
    const float inff = from_bits<float>(infinity<float>);
    check(::expm1(inf) == inf);
    check(::expm1(-inf) == -1.0);
    check(::log1p(inf) == inf);
    check(::expm1f(inff) == inff);
    check(::log1pf(inff) == inff);
    check(nan_value(::log1p(-inf)));
    const double nan = quiet_nan<double>();
    const float nanf = quiet_nan<float>();
    check(nan_value(::expm1(nan)));
    check(nan_value(::log1p(nan)));
    check(nan_value(::expm1f(nanf)));
    check(nan_value(::log1pf(nanf)));

    *cx_errno_location() = 0;
    check(::log1p(-1.0) == -inf);
    check(*cx_errno_location() == CX_ERANGE);
    *cx_errno_location() = 0;
    check(nan_value(::log1pf(-2.0f)));
    check(*cx_errno_location() == CX_EDOM);
    *cx_errno_location() = 0;
    check(::expm1(1000.0) == inf);
    check(*cx_errno_location() == CX_ERANGE);
    *cx_errno_location() = 0;
    check(::expm1f(100.0f) == inff);
    check(*cx_errno_location() == CX_ERANGE);
    return failures ? 1 : 0;
}

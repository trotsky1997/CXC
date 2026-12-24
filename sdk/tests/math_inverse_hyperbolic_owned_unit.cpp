// SPDX-License-Identifier: Apache-2.0
#include <cmath>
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
void clear_errno() noexcept { *cx_errno_location() = 0; }
void expect_errno(int value) noexcept { check(*cx_errno_location() == value); }
}

int main() {
    const double inf = from_bits<double>(infinity<double>);
    const float inff = from_bits<float>(infinity<float>);
    const double nz = from_bits<double>(sign<double>);
    const float nzf = from_bits<float>(sign<float>);
    const double nan = quiet_nan<double>();
    const float nanf = quiet_nan<float>();
    clear_errno();
    check(to_bits(::asinh(nz)) == sign<double>);
    check(to_bits(::atanh(nz)) == sign<double>);
    check(to_bits(::asinhf(nzf)) == sign<float>);
    check(to_bits(::atanhf(nzf)) == sign<float>);
    check(to_bits(::asinh(0.0)) == 0);
    check(to_bits(::atanh(0.0)) == 0);
    check(to_bits(::asinhf(0.0f)) == 0);
    check(to_bits(::atanhf(0.0f)) == 0);
    check(to_bits(::acosh(1.0)) == 0);
    check(to_bits(::acoshf(1.0f)) == 0);
    check(::asinh(inf) == inf && ::asinh(-inf) == -inf);
    check(::asinhf(inff) == inff && ::asinhf(-inff) == -inff);
    check(::acosh(inf) == inf && ::acoshf(inff) == inff);
    check(nan_value(::asinh(nan)) && nan_value(::asinhf(nanf)));
    check(nan_value(::acosh(nan)) && nan_value(::acoshf(nanf)));
    check(nan_value(::atanh(nan)) && nan_value(::atanhf(nanf)));
    expect_errno(0);

    check(::asinh(0x1p-1074) == 0x1p-1074);
    check(::atanh(-0x1p-1074) == -0x1p-1074);
    check(::asinhf(0x1p-149f) == 0x1p-149f);
    check(::atanhf(-0x1p-149f) == -0x1p-149f);
    close_to(::asinh(1.0), 0.88137358701954302523, 3e-14);
    close_to(::asinh(-3.0), -1.8184464592320668235, 3e-14);
    close_to(::acosh(2.0), 1.3169578969248167086, 3e-14);
    close_to(::acosh(10.0), 2.9932228461263808979, 3e-14);
    close_to(::atanh(0.5), 0.54930614433405484570, 3e-14);
    close_to(::atanh(-0.25), -0.25541281188299534160, 3e-14);
    close_to(::asinhf(1.0f), 0.8813735870195430f, 3e-6f);
    close_to(::asinhf(-3.0f), -1.8184464592320668f, 3e-6f);
    close_to(::acoshf(2.0f), 1.3169578969248167f, 3e-6f);
    close_to(::acoshf(10.0f), 2.993222846126381f, 3e-6f);
    close_to(::atanhf(0.5f), 0.5493061443340548f, 3e-6f);
    close_to(::atanhf(-0.25f), -0.2554128118829953f, 3e-6f);

    close_to(::acosh(1.0 + 0x1p-52), 0x1p-25.5, 1e-21);
    close_to(::acoshf(1.0f + 0x1p-23f), 0.0004882812451493617f, 1e-10f);
    close_to(::atanh(1.0 - 0x1p-53), 18.7149738751185234, 2e-12);
    close_to(::atanhf(1.0f - 0x1p-24f), 8.664339742098155f, 3e-5f);
    const double maximum = from_bits<double>(infinity<double> - 1);
    const float maximumf = from_bits<float>(infinity<float> - 1);
    close_to(::asinh(maximum), 710.47586007394394, 3e-12);
    close_to(::acosh(maximum), 710.47586007394394, 3e-12);
    close_to(::asinh(-maximum), -710.47586007394394, 3e-12);
    close_to(::asinhf(maximumf), 89.4159862326283f, 3e-4f);
    close_to(::acoshf(maximumf), 89.4159862326283f, 3e-4f);
    expect_errno(0);

    check(nan_value(::acosh(0.0))); expect_errno(CX_EDOM);
    clear_errno();
    check(nan_value(::acosh(-inf))); expect_errno(CX_EDOM);
    clear_errno();
    check(nan_value(::acoshf(0.5f))); expect_errno(CX_EDOM);
    clear_errno();
    check(nan_value(::atanh(inf))); expect_errno(CX_EDOM);
    clear_errno();
    check(nan_value(::atanhf(-2.0f))); expect_errno(CX_EDOM);
    clear_errno();
    check(::atanh(1.0) == inf); expect_errno(CX_ERANGE);
    clear_errno();
    check(::atanh(-1.0) == -inf); expect_errno(CX_ERANGE);
    clear_errno();
    check(::atanhf(1.0f) == inff); expect_errno(CX_ERANGE);
    clear_errno();
    check(::atanhf(-1.0f) == -inff); expect_errno(CX_ERANGE);
    *cx_errno_location() = CX_EIO;
    check(::asinh(0.0) == 0.0);
    check(::acosh(1.0) == 0.0);
    check(::atanh(0.0) == 0.0);
    expect_errno(CX_EIO);
    clear_errno();
    return failures ? 1 : 0;
}

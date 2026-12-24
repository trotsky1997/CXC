// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;
int failures = 0;
void check(bool condition) noexcept { if (!condition) ++failures; }
template<class T> void close_to(T actual, T expected, T tolerance) noexcept {
    const T delta = actual - expected;
    check(delta >= -tolerance && delta <= tolerance);
}
template<class T> bool nan_value(T x) noexcept {
    return is_nan<T>(to_bits(x) & ~sign<T>);
}

template<class T> void special_values(T (*s)(T) noexcept, T (*c)(T) noexcept,
                                      T (*h)(T) noexcept) noexcept {
    const T nz = from_bits<T>(sign<T>);
    const T inf = from_bits<T>(infinity<T>);
    const T nan = quiet_nan<T>();
    check(to_bits(s(T(0))) == 0);
    check(to_bits(s(nz)) == sign<T>);
    check(to_bits(h(T(0))) == 0);
    check(to_bits(h(nz)) == sign<T>);
    check(c(T(0)) == T(1) && c(nz) == T(1));
    *cx_errno_location() = 0;
    check(s(inf) == inf && s(-inf) == -inf);
    check(c(inf) == inf && c(-inf) == inf);
    check(h(inf) == T(1) && h(-inf) == T(-1));
    check(nan_value(s(nan)) && nan_value(c(nan)) && nan_value(h(nan)));
    check(*cx_errno_location() == 0);
    const T sub = from_bits<T>(1);
    check(to_bits(s(sub)) == 1 && to_bits(s(-sub)) == (sign<T> | 1));
    check(to_bits(h(sub)) == 1 && to_bits(h(-sub)) == (sign<T> | 1));
    check(c(sub) == T(1));
    check(h(T(1000)) == T(1) && h(T(-1000)) == T(-1));
    check(*cx_errno_location() == 0);
    *cx_errno_location() = 0;
    check(s(T(-1000)) == -inf);
    check(*cx_errno_location() == CX_ERANGE);
    *cx_errno_location() = 0;
    check(c(T(1000)) == inf);
    check(*cx_errno_location() == CX_ERANGE);
}

template<class T> void symmetry(T (*s)(T) noexcept, T (*c)(T) noexcept,
                               T (*h)(T) noexcept) noexcept {
    const T inputs[] = {T(0.0001), T(0.1), T(0.5), T(1), T(3), T(10), T(22)};
    for (T x : inputs) {
        check(s(-x) == -s(x));
        check(c(-x) == c(x));
        check(h(-x) == -h(x));
        check(s(x) >= x && c(x) >= T(1));
        check(h(x) > T(0) && h(x) <= T(1));
    }
}
}

int main() {
    special_values<double>(::sinh, ::cosh, ::tanh);
    special_values<float>(::sinhf, ::coshf, ::tanhf);
    symmetry<double>(::sinh, ::cosh, ::tanh);
    symmetry<float>(::sinhf, ::coshf, ::tanhf);

    close_to(::sinh(1.0), 1.1752011936438014569, 5e-15);
    close_to(::cosh(1.0), 1.5430806348152437785, 5e-15);
    close_to(::tanh(1.0), 0.7615941559557648881, 5e-15);
    close_to(::sinh(0.5), 0.5210953054937473616, 5e-15);
    close_to(::cosh(0.5), 1.1276259652063807852, 5e-15);
    close_to(::tanh(0.5), 0.4621171572600097585, 5e-15);
    close_to(::sinhf(1.0f), 1.1752011936438015f, 4e-7f);
    close_to(::coshf(1.0f), 1.5430806348152438f, 5e-7f);
    close_to(::tanhf(1.0f), 0.7615941559557649f, 3e-7f);
    close_to(::sinh(1e-8), 1e-8, 1e-23);
    close_to(::cosh(1e-4), 1.0000000050000000042, 3e-16);
    close_to(::tanh(1e-8), 1e-8, 1e-23);
    close_to(::sinhf(1e-4f), 1e-4f, 2e-11f);
    close_to(::tanhf(1e-4f), 1e-4f, 2e-11f);

    // Values beyond the exp overflow threshold still have finite sinh/cosh.
    *cx_errno_location() = 0;
    const double expected = 1.1169973830808555156e308;
    close_to(::sinh(710.0) / expected, 1.0, 2e-13);
    close_to(::cosh(710.0) / expected, 1.0, 2e-13);
    check(*cx_errno_location() == 0);
    const float expectedf = 2.244806409587e38f;
    close_to(::sinhf(89.0f) / expectedf, 1.0f, 2e-6f);
    close_to(::coshf(89.0f) / expectedf, 1.0f, 2e-6f);
    check(*cx_errno_location() == 0);
    *cx_errno_location() = 0;
    check(::coshf(89.5f) == from_bits<float>(infinity<float>));
    check(*cx_errno_location() == CX_ERANGE);
    *cx_errno_location() = 0;
    check(::sinh(710.5) == from_bits<double>(infinity<double>));
    check(*cx_errno_location() == CX_ERANGE);
    return failures ? 1 : 0;
}

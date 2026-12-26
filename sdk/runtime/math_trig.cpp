// SPDX-License-Identifier: Apache-2.0
#include "cx/math_trig.hpp"
#include "cx/math_trig_reduction.hpp"
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
using pair=trig_pair_double;
static_assert(cx::math::trig_maximum_argument==bounded_trig_maximum_argument);
template<class T> T trig(T value, unsigned operation) noexcept {
    const auto raw = to_bits(value), magnitude = raw & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    const double x = static_cast<double>(value);
    if (magnitude == infinity<T> || x > cx::math::trig_maximum_argument ||
        x < -cx::math::trig_maximum_argument) {
        *cx_errno_location() = CX_EDOM;
        return quiet_nan<T>();
    }
    if (!magnitude) return operation == 1 ? T(1) : value;
    const pair p = reduced_pair(x);
    if (operation == 0) return static_cast<T>(p.sine);
    if (operation == 1) return static_cast<T>(p.cosine);
    if (p.cosine == 0.0) {
        *cx_errno_location() = CX_ERANGE;
        const bool negative = ((to_bits(p.sine) ^ to_bits(p.cosine)) & sign<double>) != 0;
        return from_bits<T>((negative ? sign<T> : 0) | infinity<T>);
    }
    return static_cast<T>(p.sine / p.cosine);
}
}
extern "C" double sin(double value) noexcept { return trig(value, 0); }
extern "C" float sinf(float value) noexcept { return trig(value, 0); }
extern "C" double cos(double value) noexcept { return trig(value, 1); }
extern "C" float cosf(float value) noexcept { return trig(value, 1); }
extern "C" double tan(double value) noexcept { return trig(value, 2); }
extern "C" float tanf(float value) noexcept { return trig(value, 2); }
extern "C" bool cx_math_sincos(double value, double* sine, double* cosine) noexcept {
    if (!sine || !cosine) { *cx_errno_location() = CX_EINVAL; return false; }
    const auto raw = to_bits(value), magnitude = raw & ~sign<double>;
    if (magnitude >= infinity<double> || value > cx::math::trig_maximum_argument ||
        value < -cx::math::trig_maximum_argument) {
        *cx_errno_location() = CX_EDOM;
        return false;
    }
    const pair p = magnitude ? reduced_pair(value) : pair{value, 1.0};
    *sine = p.sine;
    *cosine = p.cosine;
    return true;
}

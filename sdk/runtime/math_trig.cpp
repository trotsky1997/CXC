// SPDX-License-Identifier: Apache-2.0
#include "cx/math_trig.hpp"
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
struct pair { double sine; double cosine; };
pair reduced_pair(double value) noexcept {
    constexpr double two_over_pi = 0.63661977236758134308;
    // The high part has 33 significant bits: multiplication by this interval's
    // at-most-20-bit quadrant integer is exact in binary64.
    constexpr double half_pi_high = 0x1.921fb54400000p0;
    constexpr double half_pi_low = 6.07710050650619224932e-11;
    const double nearest = value * two_over_pi;
    const int quadrant = static_cast<int>(nearest + (nearest < 0.0 ? -0.5 : 0.5));
    const double r = (value - quadrant * half_pi_high) - quadrant * half_pi_low;
    const double squared = r * r;
    double sine = r, st = r, cosine = 1.0, ct = 1.0;
    // |r| <= pi/4. Alternating sine degree 19 and cosine degree 20.
    for (int n = 1; n <= 10; ++n) {
        ct *= -squared / static_cast<double>((2 * n - 1) * (2 * n));
        cosine += ct;
        if (n <= 9) {
            st *= -squared / static_cast<double>((2 * n) * (2 * n + 1));
            sine += st;
        }
    }
    switch (static_cast<unsigned>(quadrant) & 3u) {
    case 0: return {sine, cosine};
    case 1: return {cosine, -sine};
    case 2: return {-sine, -cosine};
    default: return {-cosine, sine};
    }
}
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

// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cx::detail::math {
#if !defined(CX_RT_PRIVATE_MATH)
inline constexpr double bounded_trig_maximum_argument = 0x1p20;
#endif
// Actual existing binary64 arithmetic and operation order preserved.
struct trig_pair_double { double sine; double cosine; };
static inline trig_pair_double reduced_pair(double value) noexcept {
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

// Same bounded range reduction with genuine extended precision and
// extra alternating terms; requires the target x87 nearest-even format.
struct trig_pair_extended {long double sine;long double cosine;};
static inline trig_pair_extended reduced_pair_extended(long double value) noexcept {
    constexpr long double two_over_pi=0.636619772367581343075535053490057448L;
    constexpr long double half_pi_high=0x1.921fb54400000p0L;
    constexpr long double half_pi_low=6.077100506506192601475144209858469969e-11L;
    const long double nearest=value*two_over_pi;
    const int quadrant=static_cast<int>(nearest+(nearest<0.0L?-0.5L:0.5L));
    const long double r=(value-quadrant*half_pi_high)-quadrant*half_pi_low;
    const long double squared=r*r;
    long double sine=r,st=r,cosine=1.0L,ct=1.0L;
    // |r| <= pi/4 + rounding margin. Degree 25 and 26.
    for(int n=1;n<=13;++n) {
        ct*=-squared/static_cast<long double>((2*n-1)*(2*n));
        cosine+=ct;
        if(n<=12) {
            st*=-squared/static_cast<long double>((2*n)*(2*n+1));
            sine+=st;
        }
    }
    switch(static_cast<unsigned>(quadrant)&3u) {
    case 0:return {sine,cosine};
    case 1:return {cosine,-sine};
    case 2:return {-sine,-cosine};
    default:return {-cosine,sine};
    }
}
}

// SPDX-License-Identifier: Apache-2.0
#include "cx/math_remainder.hpp"
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
template<class T> T reduce(T x, T y, bool nearest) noexcept {
    using U = bits_t<T>;
    const U xb = to_bits(x), yb = to_bits(y);
    const U ax = xb & ~sign<T>, ay = yb & ~sign<T>;
    if (is_nan<T>(ax)) return quiet_nan<T>(xb);
    if (is_nan<T>(ay)) return quiet_nan<T>(yb);
    if (ax == infinity<T> || !ay) {
        *cx_errno_location() = CX_EDOM;
        return quiet_nan<T>();
    }
    if (!ax || ay == infinity<T>) return x;
    bool negative = (xb & sign<T>) != 0;
    U xs, ys;
    int xe, ye;
    normalize<T>(ax, xs, xe);
    normalize<T>(ay, ys, ye);
    if (xe < ye) {
        // Quotient truncates to zero. Only adjacent exponent bins can have
        // x > y/2. An exact half has even quotient zero and keeps x.
        if (nearest && ye == xe + 1 && xs > ys)
            return exact_remainder<T>((ys << 1) - xs, xe, !negative);
        return x;
    }
    U residue = xs;
    bool quotient_odd = false;
    for (int remaining = xe - ye;; --remaining) {
        quotient_odd = residue >= ys;
        if (quotient_odd) residue -= ys;
        if (!remaining) break;
        residue <<= 1;
    }
    if (nearest) {
        const U complement = ys - residue;
        if (residue > complement || (residue == complement && quotient_odd)) {
            residue = complement;
            negative = !negative;
        }
    }
    return exact_remainder<T>(residue, ye, negative);
}
}
extern "C" double fmod(double x, double y) noexcept { return reduce(x, y, false); }
extern "C" float fmodf(float x, float y) noexcept { return reduce(x, y, false); }
extern "C" double remainder(double x, double y) noexcept { return reduce(x, y, true); }
extern "C" float remainderf(float x, float y) noexcept { return reduce(x, y, true); }

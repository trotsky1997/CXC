// SPDX-License-Identifier: Apache-2.0
#include "cx/math_remquo.hpp"
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;

// remquo only promises a small number of quotient bits. Keep seven bits,
// updating modulo 128 at each binary long-division step so the exponent gap
// never becomes an integer quotient or an unbounded shift.
constexpr unsigned quotient_mask = 0x7f;

template<class T> T reduce(T x, T y, int* quotient) noexcept {
    using U = bits_t<T>;
    if (quotient) *quotient = 0;

    const U xb = to_bits(x), yb = to_bits(y);
    const U ax = xb & ~sign<T>, ay = yb & ~sign<T>;
    if (is_nan<T>(ax)) return quiet_nan<T>(xb);
    if (is_nan<T>(ay)) return quiet_nan<T>(yb);
    if (ax == infinity<T> || !ay) {
        *cx_errno_location() = CX_EDOM;
        return quiet_nan<T>();
    }
    if (!ax || ay == infinity<T>) return x;

    bool negative_remainder = (xb & sign<T>) != 0;
    U xs, ys;
    int xe, ye;
    normalize<T>(ax, xs, xe);
    normalize<T>(ay, ys, ye);

    if (xe < ye) {
        // The truncated quotient is zero. Only adjacent exponent bins can
        // have x > y/2; an exact tie has even quotient zero.
        if (ye == xe + 1 && xs > ys) {
            const U residue = (ys << 1) - xs;
            if (quotient) *quotient = (xb ^ yb) & sign<T> ? -1 : 1;
            return exact_remainder<T>(residue, xe, !negative_remainder);
        }
        return x;
    }

    U residue = xs;
    unsigned quotient_low = 0;
    bool quotient_odd = false;
    for (int remaining = xe - ye;; --remaining) {
        quotient_odd = residue >= ys;
        quotient_low = ((quotient_low << 1) | unsigned(quotient_odd)) & quotient_mask;
        if (quotient_odd) residue -= ys;
        if (!remaining) break;
        residue <<= 1;
    }

    if (residue > ys - residue ||
        (residue == ys - residue && quotient_odd)) {
        residue = ys - residue;
        negative_remainder = !negative_remainder;
        quotient_low = (quotient_low + 1) & quotient_mask;
    }

    if (quotient && quotient_low) {
        const bool negative_quotient = ((xb ^ yb) & sign<T>) != 0;
        *quotient = negative_quotient ? -int(quotient_low) : int(quotient_low);
    }
    return exact_remainder<T>(residue, ye, negative_remainder);
}
}

extern "C" double remquo(double x, double y, int* quotient) noexcept {
    return reduce(x, y, quotient);
}
extern "C" float remquof(float x, float y, int* quotient) noexcept {
    return reduce(x, y, quotient);
}

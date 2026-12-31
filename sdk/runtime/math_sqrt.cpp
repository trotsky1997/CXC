// SPDX-License-Identifier: Apache-2.0
#include "cx/math_sqrt.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
// Consume the (up to 106-bit) radicand in pairs without a 128-bit ABI.
u64 integer_sqrt(u64 significand, unsigned fraction, u64& remainder) noexcept {
    unsigned top = fraction + ((significand >> (fraction + 1)) != 0);
    unsigned count = top + 1 + fraction;
    if (count & 1) ++count;
    u64 root = 0;
    remainder = 0;
    for (unsigned consumed = 0; consumed < count; consumed += 2) {
        unsigned pair = 0;
        for (unsigned j = 0; j < 2; ++j) {
            const int bit = int(count - 1 - consumed - j) - int(fraction);
            pair = (pair << 1) | (bit >= 0 ? unsigned((significand >> bit) & 1) : 0);
        }
        remainder = (remainder << 2) | pair;
        root <<= 1;
        const u64 trial = (root << 1) | 1;
        if (remainder >= trial) { remainder -= trial; ++root; }
    }
    return root;
}
template<class T> T square_root(T value) noexcept {
    using U = bits_t<T>;
    const U raw = to_bits(value), magnitude = raw & ~sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (!magnitude) return value;
    if (raw & sign<T>) {
        *cx_errno_location() = CX_EDOM;
        return quiet_nan<T>();
    }
    if (magnitude == infinity<T>) return value;
    U significand;
    int exponent;
    normalize<T>(magnitude, significand, exponent);
    if (exponent % 2) { significand <<= 1; --exponent; }
    u64 remainder;
    u64 root = integer_sqrt(significand, binary<T>::fraction, remainder);
    // An integer radicand cannot lie exactly at a half-integer square.
    if (remainder > root) ++root;
    int output_exponent = exponent / 2;
    if (root == (u64(hidden<T>) << 1)) { root >>= 1; ++output_exponent; }
    return from_bits<T>((U(output_exponent + binary<T>::bias) << binary<T>::fraction) |
                         (U(root) & fraction_mask<T>));
}
}
extern "C" double sqrt(double value) noexcept { return square_root(value); }
extern "C" float sqrtf(float value) noexcept { return square_root(value); }

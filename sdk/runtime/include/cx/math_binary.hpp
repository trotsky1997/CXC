// SPDX-License-Identifier: Apache-2.0
#pragma once

// cxlib's scalar libm subset uses IEEE binary32/binary64 and nearest-even
// rounding. No hosted libm, floating-environment state or long double ABI.
namespace cx::detail::math {
// Arithmetic archive members share these algorithms, but must not publish
// duplicate helper symbols alongside the public decimal parser's groups.
#if defined(CX_RT_PRIVATE_MATH)
namespace {
#endif
using u32 = __UINT32_TYPE__;
using u64 = __UINT64_TYPE__;
template<class T> struct binary;
template<> struct binary<float> {
    using bits = u32;
    static constexpr unsigned fraction = 23;
    static constexpr int bias = 127;
};
template<> struct binary<double> {
    using bits = u64;
    static constexpr unsigned fraction = 52;
    static constexpr int bias = 1023;
};
template<class T> using bits_t = typename binary<T>::bits;
template<class T> constexpr bits_t<T> hidden = bits_t<T>(1) << binary<T>::fraction;
template<class T> constexpr bits_t<T> sign = bits_t<T>(1) << (sizeof(T) * 8 - 1);
template<class T> constexpr bits_t<T> infinity = sign<T> - hidden<T>;
template<class T> constexpr bits_t<T> fraction_mask = hidden<T> - 1;

static_assert(sizeof(float) == 4 && sizeof(double) == 8);
template<class T> bits_t<T> to_bits(T value) noexcept {
    bits_t<T> result;
    __builtin_memcpy(&result, &value, sizeof(result));
    return result;
}
template<class T> T from_bits(bits_t<T> value) noexcept {
    T result;
    __builtin_memcpy(&result, &value, sizeof(result));
    return result;
}
template<class T> T quiet_nan(bits_t<T> source = 0) noexcept {
    return from_bits<T>(source | infinity<T> | (hidden<T> >> 1));
}
template<class T> bool is_nan(bits_t<T> magnitude) noexcept {
    return magnitude > infinity<T>;
}
// Positive finite, nonzero input. exponent is the unbiased exponent of the
// normalized hidden bit; significand contains that bit and the fraction.
template<class T> void normalize(bits_t<T> magnitude, bits_t<T>& significand,
                                 int& exponent) noexcept {
    constexpr unsigned f = binary<T>::fraction;
    const auto field = magnitude >> f;
    significand = magnitude & fraction_mask<T>;
    exponent = field ? int(field) - binary<T>::bias : 1 - binary<T>::bias;
    if (field) significand |= hidden<T>;
    else while (significand < hidden<T>) { significand <<= 1; --exponent; }
}
// The remainder of two representable binary inputs is exact. Any shift into
// the subnormal region therefore discards only zero bits.
template<class T> T exact_remainder(bits_t<T> magnitude, int exponent, bool negative) noexcept {
    if (!magnitude) return from_bits<T>(negative ? sign<T> : 0);
    while (magnitude < hidden<T>) { magnitude <<= 1; --exponent; }
    constexpr int minimum = 1 - binary<T>::bias;
    bits_t<T> encoded;
    if (exponent < minimum)
        encoded = magnitude >> (minimum - exponent);
    else
        encoded = (bits_t<T>(exponent + binary<T>::bias) << binary<T>::fraction) |
                  (magnitude & fraction_mask<T>);
    return from_bits<T>(encoded | (negative ? sign<T> : 0));
}
}
#if defined(CX_RT_PRIVATE_MATH)
}
#endif

// SPDX-License-Identifier: Apache-2.0
#include "cx/math_scale.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
template<class T> T scale(T value, int amount) noexcept {
    using U = bits_t<T>;
    const U raw = to_bits(value), magnitude = raw & ~sign<T>, s = raw & sign<T>;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (!magnitude || magnitude == infinity<T>) return value;
    U significand;
    int exponent;
    normalize<T>(magnitude, significand, exponent);
    const long long target = static_cast<long long>(exponent) + amount;
    constexpr int minimum = 1 - binary<T>::bias;
    if (target > binary<T>::bias) {
        *cx_errno_location() = CX_ERANGE;
        return from_bits<T>(s | infinity<T>);
    }
    if (target >= minimum)
        return from_bits<T>(s | (U(target + binary<T>::bias) << binary<T>::fraction) |
                            (significand & fraction_mask<T>));
    const long long shift = minimum - target;
    constexpr unsigned precision = binary<T>::fraction + 1;
    if (shift > precision) {
        *cx_errno_location() = CX_ERANGE;
        return from_bits<T>(s);
    }
    const U quotient = significand >> unsigned(shift);
    const U remainder = significand & ((U(1) << unsigned(shift)) - 1);
    const U halfway = U(1) << (unsigned(shift) - 1);
    const U rounded = quotient + (remainder > halfway ||
                                    (remainder == halfway && (quotient & 1)) ? 1 : 0);
    if (remainder) *cx_errno_location() = CX_ERANGE;
    return from_bits<T>(s | rounded);
}
template<class T> T decompose(T value, int* exponent) noexcept {
    const auto raw = to_bits(value), magnitude = raw & ~sign<T>;
    if (!exponent) { *cx_errno_location() = CX_EINVAL; return quiet_nan<T>(); }
    *exponent = 0;
    if (is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if (!magnitude || magnitude == infinity<T>) return value;
    bits_t<T> significand;
    int e;
    normalize<T>(magnitude, significand, e);
    *exponent = e + 1;
    return from_bits<T>((raw & sign<T>) |
             (bits_t<T>(binary<T>::bias - 1) << binary<T>::fraction) |
             (significand & fraction_mask<T>));
}
template<class T> T split(T value, T* integral) noexcept {
    using U = bits_t<T>;
    const U raw = to_bits(value), magnitude = raw & ~sign<T>, s = raw & sign<T>;
    if (!integral) { *cx_errno_location() = CX_EINVAL; return quiet_nan<T>(); }
    if (is_nan<T>(magnitude)) { *integral = quiet_nan<T>(raw); return *integral; }
    if (magnitude == infinity<T>) { *integral = value; return from_bits<T>(s); }
    const int exponent = int(magnitude >> binary<T>::fraction) - binary<T>::bias;
    if (exponent < 0) { *integral = from_bits<T>(s); return value; }
    if (exponent >= int(binary<T>::fraction)) {
        *integral = value;
        return from_bits<T>(s);
    }
    const U mask = (U(1) << (binary<T>::fraction - unsigned(exponent))) - 1;
    *integral = from_bits<T>(raw & ~mask);
    if (!(raw & mask)) return from_bits<T>(s);
    return value - *integral;
}
}
extern "C" double frexp(double value, int* exponent) noexcept { return decompose(value, exponent); }
extern "C" float frexpf(float value, int* exponent) noexcept { return decompose(value, exponent); }
extern "C" double ldexp(double value, int exponent) noexcept { return scale(value, exponent); }
extern "C" float ldexpf(float value, int exponent) noexcept { return scale(value, exponent); }
extern "C" double scalbn(double value, int exponent) noexcept { return scale(value, exponent); }
extern "C" float scalbnf(float value, int exponent) noexcept { return scale(value, exponent); }
extern "C" double modf(double value, double* integral) noexcept { return split(value, integral); }
extern "C" float modff(float value, float* integral) noexcept { return split(value, integral); }

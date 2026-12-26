// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstring>

static_assert(sizeof(float)==4 && sizeof(double)==8 && sizeof(long double)==16);
static_assert(__FLT_RADIX__==2&&__FLT_MANT_DIG__==24&&__DBL_MANT_DIG__==53&&__LDBL_MANT_DIG__==64);
namespace cx::rt::native_float_detail {
using u32=unsigned int;
using u64=unsigned long;
static_assert(sizeof(u32)==4&&sizeof(u64)==8);
constexpr u32 bits(float value) noexcept {return __builtin_bit_cast(u32,value);}
constexpr u64 bits(double value) noexcept {return __builtin_bit_cast(u64,value);}
struct extended_bits {u64 significand;unsigned short sign_exponent;};
static inline extended_bits bits(long double value) noexcept {
    // Actual Linux x86-64 canonical x87 storage: read only the ten
    // meaningful bytes, not its six bytes of padding.
    extended_bits result{};
    const auto* raw=reinterpret_cast<const unsigned char*>(&value);
    std::memcpy(&result.significand,raw,8);
    std::memcpy(&result.sign_exponent,raw+8,2);
    return result;
}
}
namespace std {
// Exact finite fundamental classification only. The runtime predicates
// examine representation bits rather than comparing signaling NaNs.
#define CX_NATIVE_BINARY_CLASS(T,U,S,I,N) \
constexpr bool isnan(T x) noexcept {return (cx::rt::native_float_detail::bits(x)&~U(S))>U(I);} \
constexpr bool isinf(T x) noexcept {return (cx::rt::native_float_detail::bits(x)&~U(S))==U(I);} \
constexpr bool isfinite(T x) noexcept {return (cx::rt::native_float_detail::bits(x)&~U(S))<U(I);} \
constexpr bool isnormal(T x) noexcept {const auto m=cx::rt::native_float_detail::bits(x)&~U(S);return m>=U(N)&&m<U(I);} \
constexpr bool signbit(T x) noexcept {return (cx::rt::native_float_detail::bits(x)&U(S))!=U(0);}
CX_NATIVE_BINARY_CLASS(float,cx::rt::native_float_detail::u32,0x80000000u,0x7f800000u,0x00800000u)
CX_NATIVE_BINARY_CLASS(double,cx::rt::native_float_detail::u64,0x8000000000000000ul,0x7ff0000000000000ul,0x0010000000000000ul)
#undef CX_NATIVE_BINARY_CLASS
// Constant classification uses the actual CXC evaluator for x87,
// runtime classification reads the canonical target object representation.
constexpr bool isnan(long double x) noexcept {
    if consteval {return __builtin_isnan(x)!=0;}
    else {const auto b=cx::rt::native_float_detail::bits(x);return (b.sign_exponent&0x7fff)==0x7fff&&b.significand!=0x8000000000000000ul;}
}
constexpr bool isinf(long double x) noexcept {
    if consteval {return __builtin_isinf(x)!=0;}
    else {const auto b=cx::rt::native_float_detail::bits(x);return (b.sign_exponent&0x7fff)==0x7fff&&b.significand==0x8000000000000000ul;}
}
constexpr bool isfinite(long double x) noexcept {
    if consteval {return __builtin_isfinite(x)!=0;}
    else {return (cx::rt::native_float_detail::bits(x).sign_exponent&0x7fff)!=0x7fff;}
}
constexpr bool isnormal(long double x) noexcept {
    if consteval {return __builtin_isnormal(x)!=0;}
    else {const auto e=cx::rt::native_float_detail::bits(x).sign_exponent&0x7fff;return e!=0&&e!=0x7fff;}
}
constexpr bool signbit(long double x) noexcept {
    if consteval {return __builtin_signbit(x)!=0;}
    else {return (cx::rt::native_float_detail::bits(x).sign_exponent&0x8000)!=0;}
}
}

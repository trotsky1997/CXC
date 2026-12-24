// SPDX-License-Identifier: Apache-2.0
#ifndef CX_STDBIT_HPP
#define CX_STDBIT_HPP

#include <cx/bit.hpp>

namespace cx::rt
{
// C23 stdbit operations over the unsigned fundamental integer types.
// The overload set intentionally follows the five standard C unsigned types.
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_leading_zeros(T value) noexcept { return static_cast<unsigned int>(countl_zero(value)); }
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_leading_ones(T value) noexcept { return static_cast<unsigned int>(countl_one(value)); }
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_trailing_zeros(T value) noexcept { return static_cast<unsigned int>(countr_zero(value)); }
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_trailing_ones(T value) noexcept { return static_cast<unsigned int>(countr_one(value)); }
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_count_ones(T value) noexcept { return static_cast<unsigned int>(popcount(value)); }
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_count_zeros(T value) noexcept { return static_cast<unsigned int>(bit_detail::digits<T>() - popcount(value)); }
template<class T> requires bit_detail::unsigned_integer<T>
constexpr bool stdc_has_single_bit(T value) noexcept { return has_single_bit(value); }
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_bit_width(T value) noexcept { return static_cast<unsigned int>(bit_width(value)); }

template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_first_leading_zero(T value) noexcept {return value==static_cast<T>(~T(0))?0:stdc_leading_ones(value)+1;}
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_first_leading_one(T value) noexcept {return value?stdc_leading_zeros(value)+1:0;}
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_first_trailing_zero(T value) noexcept {return value==static_cast<T>(~T(0))?0:stdc_trailing_ones(value)+1;}
template<class T> requires bit_detail::unsigned_integer<T>
constexpr unsigned int stdc_first_trailing_one(T value) noexcept {return value?stdc_trailing_zeros(value)+1:0;}
template<class T> requires bit_detail::unsigned_integer<T>
constexpr T stdc_bit_floor(T value) noexcept { return bit_floor(value); }
template<class T> requires bit_detail::unsigned_integer<T>
constexpr T stdc_bit_ceil(T value) noexcept { return bit_ceil(value); }
}

#endif

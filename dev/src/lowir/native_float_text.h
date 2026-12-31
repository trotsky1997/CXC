// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir/literals.h"
#include "lowir/hex_float_text.h"
#if __STDC_HOSTED__
#include "../../../sdk/runtime/include/cx/decimal_digits_core.hpp"
#else
#include <cx/decimal_digits_core.hpp>
#endif
#include <cstdlib>

// The freestanding Linux writer spells finite values from their original
// IEEE/x87 fields. It needs neither a variadic formatter nor a locale.
namespace lowir::detail {

inline void append_exponent(std::string& out, int exponent)
{
	out.push_back(exponent < 0 ? '-' : '+');
	unsigned value = static_cast<unsigned>(exponent < 0 ? -exponent : exponent);
	char reversed[5]; // largest magnitude: 16385
	unsigned count = 0;
	do
	{
		reversed[count++] = static_cast<char>('0' + value % 10);
		value /= 10;
	} while (value);
	if (count < 2)
		out.push_back('0');
	while (count)
		out.push_back(reversed[--count]);
}

// Reproduce %a for the promoted float or double, %La for x87. The high
// nibble is the digit before the radix point. Trim only fractional zeros.
inline void append_subnormal(std::string& out, TypeKind kind, uint64_t significand)
{
	int exponent = -16385;
	if (kind == TypeKind::F32)
	{
		// A nonzero binary32 subnormal is normal in binary64. Move its
		// leading bit to position 60 and compensate in the exponent.
		exponent = 60 - 149;
		while ((significand >> 60) == 0)
		{
			significand <<= 1;
			--exponent;
		}
	}
	else if (kind == TypeKind::F64)
	{
		significand <<= 8;
		exponent = -1022;
	}
	append_float_hex(out, significand >> 60, significand << 4);
	out.push_back('p');
	append_exponent(out, exponent);
}

template<std::size_t Capacity>
void append_general(std::string& out, const cx::detail::fp::digits<Capacity>& exact, int precision, bool marked)
{
	// expand has already removed trailing zeros. A count above precision+1
	// therefore proves a nonzero tail after the first discarded digit.
	// Keep that evidence for ties to even, leaving the full expansion
	// untouched for a possible second rounding to 21 digits.
	cx::detail::fp::digits<23> digits;
	digits.point = exact.point;
	digits.count = exact.count < 23 ? exact.count : 23;
	for (int i = 0; i < digits.count; ++i)
		digits.text[i] = exact.text[i];
	digits.round(precision);
	const int exponent = digits.point - 1;
	if (exponent < -4 || exponent >= precision)
	{
		out.push_back(digits.text[0]);
		if (digits.count > 1)
		{
			out.push_back('.');
			out.append(digits.text + 1, digits.count - 1);
		}
		out.push_back('e');
		append_exponent(out, exponent);
	}
	else if (digits.point <= 0)
	{
		out += "0.";
		out.append(-digits.point, '0');
		out.append(digits.text, digits.count);
	}
	else if (digits.point >= digits.count)
	{
		out.append(digits.text, digits.count);
		out.append(digits.point - digits.count, '0');
		if (marked)
			out += ".0";
	}
	else
	{
		out.append(digits.text, digits.point);
		out.push_back('.');
		out.append(digits.text + digits.point, digits.count - digits.point);
	}
}

inline void append_native_finite(std::string& out, TypeKind kind, const Literal& bits, bool negative, bool marked)
{
	const auto first = out.size();
	if (negative)
		out.push_back('-');
	if (kind == TypeKind::F80)
	{
		const int encoded = static_cast<int>(bits.high & 0x7fff);
		if (!encoded && bits.low != 0 && (bits.low >> 63) == 0)
		{
			append_subnormal(out, kind, bits.low);
			return;
		}
		// An unnormal encoding (a nonzero finite exponent with the
		// explicit integer bit clear) has no x87 numeric value.
		if (encoded && (bits.low >> 63) == 0)
		{
			out += "nan";
			return;
		}
		cx::detail::fp::x87_full exact;
		cx::detail::fp::expand_x87(exact, bits.low, (encoded ? encoded : 1) - 16383 - 63);
		append_general(out, exact, 20, false);
		if (std::strtold(out.c_str() + first, nullptr) != float_value(kind, bits))
		{
			out.resize(first + (negative ? 1 : 0));
			append_general(out, exact, 21, false);
		}
		return;
	}
	const bool single = kind == TypeKind::F32;
	const int width = single ? 23 : 52;
	const int encoded = static_cast<int>((bits.low >> width) & (single ? 0xff : 0x7ff));
	const uint64_t hidden = uint64_t(1) << width;
	const uint64_t fraction = bits.low & (hidden - 1);
	if (!encoded && fraction)
	{
		append_subnormal(out, kind, fraction);
		return;
	}
	cx::detail::fp::full exact;
	cx::detail::fp::expand(exact, encoded ? hidden | fraction : 0, encoded - (single ? 127 : 1023) - width);
	append_general(out, exact, 20, !single && marked);
}
} // namespace lowir::detail

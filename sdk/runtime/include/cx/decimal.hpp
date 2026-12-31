// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <charconv>
#include "decimal_representation.hpp"

namespace cx::detail::fp {
template<class T>
constexpr std::to_chars_result convert(char* first, char* last, T value, std::chars_format fmt = {},
									   int precision = -1) noexcept
{
	const representation body(value, fmt, precision);
	const auto n = body.length() + body.negative;
	if (first == last || n > size_t(last - first))
		return { last, std::errc::value_too_large };
	if (body.negative)
		*first++ = '-';
	auto copy = [&](string_view v) {
		for (char c : v)
			*first++ = c;
	};
	body.emit(copy);
	return { first, {} };
}

// Read a decimal or hexadecimal literal as an exact ratio, then round once.
// Every binary64 midpoint has fewer than 771 significant decimal digits.
// Keeping 810 digits plus a sticky bit therefore resolves ties even for
// arbitrarily long input, without allocating storage proportional to it.
struct natural
{
	uint32_t data[96]{};
	int used = 1;
	constexpr explicit natural(uint32_t init = 0) { data[0] = init; }
	constexpr int width() const { return (used - 1) * 32 + int(std::bit_width(data[used - 1])); }
	constexpr int compare(const natural& other) const
	{
		if (used != other.used)
			return used - other.used;
		for (int i = used; i--;)
			if (data[i] != other.data[i])
				return data[i] < other.data[i] ? -1 : 1;
		return 0;
	}
	constexpr void subtract(const natural& other)
	{
		uint64_t borrow = 0;
		for (int i = 0; i < used; ++i)
		{
			const auto value = uint64_t(data[i]) - (i < other.used ? other.data[i] : 0u) - borrow;
			data[i] = uint32_t(value);
			borrow = value >> 63;
		}
		while (used > 1 && !data[used - 1])
			--used;
	}
	constexpr void multiply(uint32_t factor, uint32_t extra = 0)
	{
		uint64_t carry = extra;
		for (int i = 0; i < used; ++i)
		{
			carry += uint64_t(data[i]) * factor;
			data[i] = uint32_t(carry);
			carry >>= 32;
		}
		if (carry)
		{
			if (used == 96)
				__builtin_trap();
			data[used++] = uint32_t(carry);
		}
	}
	constexpr void left(int n)
	{
		if (n <= 0)
			return;
		int words = n / 32;
		if (words)
		{
			if (used + words > 96)
				__builtin_trap();
			for (int i = used; i--;)
				data[i + words] = data[i];
			for (int i = 0; i < words; ++i)
				data[i] = 0;
			used += words;
		}
		if (n % 32)
			multiply(1u << (n % 32));
	}
	constexpr void power5(int n)
	{
		while (n >= 13)
		{
			multiply(1220703125u);
			n -= 13;
		}
		if (n > 0)
		{
			uint32_t factor = 1;
			while (n-- > 0)
				factor *= 5;
			multiply(factor);
		}
	}
};

// Normalize to [1,2), extract only the significant bits that fit in the
// target (fewer for subnormals), and compare the remainder with one half.
template<class T>
constexpr bool store_fraction(T& output, natural& num, int power, bool hex, bool negative, bool sticky)
{
	using info = binary<T>;
	using bits = typename info::bits;
	natural den(1);
	if (!hex)
	{
		if (power > 0)
			num.power5(power);
		else
			den.power5(-power);
	}
	int ratio = num.width() - den.width();
	if (ratio < 0)
		num.left(-ratio);
	else
		den.left(ratio);
	if (num.compare(den) < 0)
	{
		num.left(1);
		--ratio;
	}
	int exponent = power + ratio;
	constexpr int lowest = 1 - info::bias();
	if (exponent > info::bias() || exponent < lowest - info::fraction() - 1)
		return false;
	int n = info::fraction() + 1;
	if (exponent < lowest)
	{
		n -= lowest - exponent;
		exponent = lowest;
	}
	bits mantissa = 0;
	for (int i = 0; i < n; ++i)
	{
		mantissa <<= 1;
		if (num.compare(den) >= 0)
		{
			++mantissa;
			num.subtract(den);
		}
		num.left(1);
	}
	const int midpoint = num.compare(den);
	if (midpoint > 0 || (midpoint == 0 && (sticky || (mantissa & 1))))
		++mantissa;
	if (!mantissa)
		return false;
	const bits encoded = (bits(exponent - lowest) << info::fraction()) + mantissa;
	if (encoded >= info::infinity())
		return false;
	output = std::bit_cast<T>(bits(encoded | (negative ? info::sign() : 0)));
	return true;
}

constexpr bool same_letter(char input, char lower)
{
	return input == lower || input == lower - ('a' - 'A');
}
constexpr bool consume_word(const char*& first, const char* last, string_view word)
{
	auto p = first;
	for (auto c : word)
	{
		if (p == last || !same_letter(*p, c))
			return false;
		++p;
	}
	first = p;
	return true;
}
template<class T>
constexpr std::from_chars_result parse(const char* first, const char* last, T& output, std::chars_format style) noexcept
{
	using info = binary<T>;
	using bits = typename info::bits;
	const char* p = first;
	const bool negative = p != last && *p == '-';
	if (negative)
		++p;
	const bits sign = negative ? info::sign() : 0;
	if (consume_word(p, last, "inf"))
	{
		consume_word(p, last, "inity");
		output = std::bit_cast<T>(bits(sign | info::infinity()));
		return { p, {} };
	}
	if (consume_word(p, last, "nan"))
	{
		if (p != last && *p == '(')
		{
			const char* payload = p + 1;
			while (payload != last && (digit_value(*payload) < 36 || *payload == '_'))
				++payload;
			if (payload != last && *payload == ')')
				p = payload + 1;
		}
		output = std::bit_cast<T>(bits(sign | info::infinity() | (info::implicit() >> 1)));
		return { p, {} };
	}

	const bool hex = style == std::chars_format::hex;
	const unsigned base = hex ? 16u : 10u;
	const int limit = hex ? 128 : 810;
	constexpr long long ceiling = 1LL << 58;
	natural value;
	long long scale = 0, exponent = 0;
	bool dot = false, any = false, sticky = false;
	int n = 0;
	while (p != last)
	{
		if (*p == '.' && !dot)
		{
			dot = true;
			++p;
			continue;
		}
		unsigned digit = digit_value(*p);
		if (digit >= base)
			break;
		any = true;
		if (n == limit)
		{
			if (!dot && scale < ceiling)
				++scale;
			sticky |= digit != 0;
		}
		else
		{
			if (dot && scale > -ceiling)
				--scale;
			if (digit || n)
			{
				value.multiply(base, digit);
				++n;
			}
		}
		++p;
	}
	if (!any)
		return { first, std::errc::invalid_argument };
	bool exponent_found = false;
	if (style != std::chars_format::fixed && p != last && same_letter(*p, hex ? 'p' : 'e'))
	{
		auto q = p + 1;
		bool minus = q != last && *q == '-';
		if (q != last && (minus || *q == '+'))
			++q;
		const auto digits_begin = q;
		while (q != last && *q >= '0' && *q <= '9')
		{
			if (exponent < ceiling)
				exponent = exponent * 10 + (*q - '0');
			++q;
		}
		if (q != digits_begin)
		{
			if (minus)
				exponent = -exponent;
			exponent_found = true;
			p = q;
		}
	}
	if (!exponent_found && style == std::chars_format::scientific)
		return { first, std::errc::invalid_argument };
	if (!n)
	{
		output = std::bit_cast<T>(sign);
		return { p, {} };
	}
	scale = scale * (hex ? 4 : 1) + exponent;
	// Bound both the powers of five and the number of storage limbs.
	const auto top = scale + (hex ? value.width() : n) - 1;
	if (top > (hex ? 1023 : 308) || top < (hex ? -1075 : -324) ||
		!store_fraction(output, value, int(scale), hex, negative, sticky))
		return { p, std::errc::result_out_of_range };
	return { p, {} };
}
}

namespace std {
constexpr to_chars_result to_chars(char* first, char* last, float value) noexcept
{
	return ::cx::detail::fp::convert(first, last, value);
}
constexpr to_chars_result to_chars(char* first, char* last, float value, chars_format fmt) noexcept
{
	return ::cx::detail::fp::convert(first, last, value, fmt);
}
constexpr to_chars_result to_chars(char* first, char* last, float value, chars_format fmt, int precision) noexcept
{
	return ::cx::detail::fp::convert(first, last, value, fmt,
									 precision < 0 && fmt != chars_format::hex ? 6 : precision);
}
constexpr to_chars_result to_chars(char* first, char* last, double value) noexcept
{
	return ::cx::detail::fp::convert(first, last, value);
}
constexpr to_chars_result to_chars(char* first, char* last, double value, chars_format fmt) noexcept
{
	return ::cx::detail::fp::convert(first, last, value, fmt);
}
constexpr to_chars_result to_chars(char* first, char* last, double value, chars_format fmt, int precision) noexcept
{
	return ::cx::detail::fp::convert(first, last, value, fmt,
									 precision < 0 && fmt != chars_format::hex ? 6 : precision);
}
constexpr from_chars_result from_chars(const char* first, const char* last, float& value,
									   chars_format fmt = chars_format::general) noexcept
{
	return ::cx::detail::fp::parse(first, last, value, fmt);
}
constexpr from_chars_result from_chars(const char* first, const char* last, double& value,
									   chars_format fmt = chars_format::general) noexcept
{
	return ::cx::detail::fp::parse(first, last, value, fmt);
}
}

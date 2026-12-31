// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/charconv_integer.hpp requires the freestanding SDK; use <charconv> when hosted"
#endif

#include <limits>
#include <type_traits>
#if defined(CX_NATIVE_SELECTED_CHARCONV)
#include <system_error>
#else
#include <bits/error_constants.h>
#define __glibcxx_want_to_chars
#define __glibcxx_want_constexpr_charconv
#define __glibcxx_want_freestanding_charconv
#include <bits/version.h>
#endif

namespace std {
struct to_chars_result
{
	char* ptr;
	errc ec;
	friend bool operator==(const to_chars_result&, const to_chars_result&) = default;
#if __cplusplus > 202302L
	constexpr explicit operator bool() const noexcept { return ec == errc{}; }
#endif
};
struct from_chars_result
{
	const char* ptr;
	errc ec;
	friend bool operator==(const from_chars_result&, const from_chars_result&) = default;
#if __cplusplus > 202302L
	constexpr explicit operator bool() const noexcept { return ec == errc{}; }
#endif
};
enum class chars_format
{
	scientific = 1,
	fixed = 2,
	general = 3,
	hex = 4
};
constexpr chars_format operator|(chars_format lhs, chars_format rhs) noexcept
{
	return static_cast<chars_format>(int(lhs) | int(rhs));
}
constexpr chars_format& operator|=(chars_format& lhs, chars_format rhs) noexcept
{
	return lhs = lhs | rhs;
}
constexpr chars_format operator&(chars_format lhs, chars_format rhs) noexcept
{
	return static_cast<chars_format>(int(lhs) & int(rhs));
}
constexpr chars_format& operator&=(chars_format& lhs, chars_format rhs) noexcept
{
	return lhs = lhs & rhs;
}
constexpr chars_format operator^(chars_format lhs, chars_format rhs) noexcept
{
	return static_cast<chars_format>(int(lhs) ^ int(rhs));
}
constexpr chars_format& operator^=(chars_format& lhs, chars_format rhs) noexcept
{
	return lhs = lhs ^ rhs;
}
constexpr chars_format operator~(chars_format v) noexcept
{
	return static_cast<chars_format>(~int(v));
}
}

namespace cx::detail {
template<class I>
concept convertible_integer = std::is_integral_v<I> && !std::is_same_v<I, bool> && !std::is_same_v<I, wchar_t> &&
	!std::is_same_v<I, char8_t> && !std::is_same_v<I, char16_t> && !std::is_same_v<I, char32_t>;
constexpr unsigned int digit_value(char c) noexcept
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'z')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'Z')
		return c - 'A' + 10;
	return 36;
}
}

namespace std {
template<::cx::detail::convertible_integer I>
constexpr to_chars_result to_chars(char* first, char* last, I value, int base = 10) noexcept
{
	if (base < 2 || base > 36)
		__builtin_trap();
	using U = make_unsigned_t<I>;
	bool minus = false;
	if constexpr (is_signed_v<I>)
		minus = value < 0;
	auto mag = static_cast<U>(value);
	if (minus)
		mag = U(0) - mag;
	char reversed[numeric_limits<U>::digits];
	size_t length = 0;
	do
	{
		reversed[length++] = "0123456789abcdefghijklmnopqrstuvwxyz"[mag % static_cast<U>(base)];
		mag /= static_cast<U>(base);
	} while (mag);
	if (first == last || size_t(last - first) < length + minus)
		return { last, errc::value_too_large };
	if (minus)
		*first++ = '-';
	do
	{
		*first++ = reversed[--length];
	} while (length);
	return { first, {} };
}
to_chars_result to_chars(char*, char*, bool, int = 10) = delete;

template<::cx::detail::convertible_integer I>
constexpr from_chars_result from_chars(const char* first, const char* last, I& result, int base = 10) noexcept
{
	if (base < 2 || base > 36)
		__builtin_trap();
	using U = make_unsigned_t<I>;
	const char* p = first;
	const bool minus = is_signed_v<I> && p != last && *p == '-';
	if (minus)
		++p;
	const char* start = p;
	const U limit = minus ? U(0) - U(numeric_limits<I>::min()) : U(numeric_limits<I>::max());
	const U radix = U(base), maxprev = limit / radix, maxlast = limit % radix;
	bool overflow = false;
	U value = 0;
	while (p != last)
	{
		auto d = ::cx::detail::digit_value(*p);
		if (d >= unsigned(base))
			break;
		if (value > maxprev || (value == maxprev && d > maxlast))
			overflow = true;
		if (!overflow)
			value = U(value * radix + d);
		++p;
	}
	if (p == start)
		return { first, errc::invalid_argument };
	if (overflow)
		return { p, errc::result_out_of_range };
	if constexpr (is_signed_v<I>) {
        if (minus) {
            const U positive_limit = U(numeric_limits<I>::max());
            result = value > positive_limit ? numeric_limits<I>::min() : I(-static_cast<I>(value));
        } else result = static_cast<I>(value);
    } else result = static_cast<I>(value);
	return { p, {} };
}
}


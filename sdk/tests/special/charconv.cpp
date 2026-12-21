// SPDX-License-Identifier: Apache-2.0
#include <bit>
#include <charconv>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <print>
#include <string_view>
#include <type_traits>

using format = std::chars_format;
using error = std::errc;

constexpr bool integers()
{
	char digits[68]{};
	for (int base = 2; base <= 36; ++base)
	{
		for (auto n :
			 { 0ll, 1ll, -1ll, 42ll, std::numeric_limits<long long>::min(), std::numeric_limits<long long>::max() })
		{
			auto r = std::to_chars(digits, digits + sizeof digits, n, base);
			if (r.ec != error{} || std::to_chars(digits, r.ptr - 1, n, base).ec != error::value_too_large)
				return false;
			r = std::to_chars(digits, digits + sizeof digits, n, base);
			long long back = 0;
			auto b = std::from_chars(digits, r.ptr, back, base);
			if (b.ptr != r.ptr || b.ec != error{} || n != back)
				return false;
		}
	}
	constexpr char raw[] = "-128!256x";
	signed char a = 0;
	unsigned char b = 2;
	auto ra = std::from_chars(raw, raw + 9, a);
	auto rb = std::from_chars(raw + 5, raw + 9, b);
	auto bad = std::from_chars(raw, raw + 4, b);
	return ra.ec == error{} && ra.ptr == raw + 4 && a == -128 && rb.ec == error::result_out_of_range &&
		rb.ptr == raw + 8 && b == 2 && bad.ptr == raw && bad.ec == error::invalid_argument;
}
static_assert(integers());

template<class F>
bool round_trip(F value)
{
	using bits = std::conditional_t<sizeof(F) == 4, std::uint32_t, std::uint64_t>;
	if (__builtin_isnan(value))
		return true;
	for (auto f : { format{}, format::fixed, format::scientific, format::general, format::hex })
	{
		char buf[448]{};
		auto a = f == format{} ? std::to_chars(buf, buf + sizeof buf, value)
							   : std::to_chars(buf, buf + sizeof buf, value, f);
		F back{};
		if (a.ec != error{})
			return false;
		auto b = std::from_chars(buf, a.ptr, back, f == format{} ? format::general : f);
		if (b.ptr != a.ptr || b.ec != error{} || std::bit_cast<bits>(value) != std::bit_cast<bits>(back))
			return false;
	}
	return true;
}
template<class F>
bool sample(F v)
{
	if (!round_trip(v))
		return false;
	std::println("{}|{:f}|{:.0f}|{:.4f}|{:e}|{:.10E}|{:g}|{:#.3G}|{:.19g}|{:+015.3e}|{:a}|{:#.0A}|{:.2a}|{:#}|{:.3}", v,
				 v, v, v, v, v, v, v, v, v, v, v, v, v, v);
	return true;
}

template<class F>
bool edges()
{
	using limits = std::numeric_limits<F>;
	for (F v : { F(0),
				 F(-0.),
				 F(1),
				 F(2.5),
				 F(3.5),
				 F(-3550.5),
				 F(1e-4),
				 F(1e-5),
				 F(1e5),
				 F(1e6),
				 F(1e7),
				 F(1e15),
				 F(1e16),
				 F(1e23),
				 F(0.1),
				 limits::min(),
				 limits::denorm_min(),
				 limits::max(),
				 limits::infinity(),
				 -limits::infinity(),
				 limits::quiet_NaN() })
		if (!sample(v))
			return false;
	return true;
}

#ifndef __STDC_HOSTED__
#error "hosted mode must be explicit"
#endif
#if !__STDC_HOSTED__
constexpr bool boundary()
{
	auto check = [](std::string_view input, format style, std::size_t consumed, error ec, double expected) {
		double x = -42;
		auto r = std::from_chars(input.data(), input.data() + input.size(), x, style);
		return r.ptr == input.data() + consumed && r.ec == ec &&
			std::bit_cast<std::uint64_t>(x) == std::bit_cast<std::uint64_t>(expected);
	};
	using lim = std::numeric_limits<double>;
	char buf[4]{};
	auto r = std::to_chars(buf, buf + sizeof buf, -1.25);
	return r.ec == error::value_too_large && r.ptr == buf + sizeof buf &&
		check(" -1", format::general, 0, error::invalid_argument, -42) && check("1e+", format::general, 1, {}, 1) &&
		check("-0e+9", format::fixed, 2, {}, -0.) && check("+1", format::general, 0, error::invalid_argument, -42) &&
		check("1e-", format::scientific, 0, error::invalid_argument, -42) &&
		check("1e-9999!", format::general, 7, error::result_out_of_range, -42) &&
		check("1e+9999!", format::general, 7, error::result_out_of_range, -42) &&
		check("1p-1075", format::hex, 7, error::result_out_of_range, -42) &&
		check("1.0000001p-1075", format::hex, 15, {}, lim::denorm_min()) &&
		check("1.00000000000008p0", format::hex, 18, {}, 1.) &&
		check("-NaN(tag)", format::hex, 9, {}, -lim::quiet_NaN()) &&
		check("2.4703282292062328e-324", format::general, 23, {}, lim::denorm_min()) &&
		check("-InFiniTy!", format::general, 9, {}, -lim::infinity());
}
static_assert(boundary());
constexpr bool sticky()
{
	constexpr std::string_view midpoint = "1.00000000000000011102230246251565404236316680908203125";
	char digits[1200];
	for (std::size_t i = 0; i < sizeof digits; ++i)
		digits[i] = i < midpoint.size() ? midpoint[i] : '0';
	double f;
	if (std::from_chars(digits, digits + sizeof digits, f).ec != error{} || f != 1)
		return false;
	digits[sizeof digits - 1] = '1';
	return std::from_chars(digits, digits + sizeof digits, f).ec == error{} &&
		f == 1 + std::numeric_limits<double>::epsilon();
}
#endif

int main()
{
#if !__STDC_HOSTED__
	if (!boundary() || !sticky())
		return 3;
#endif
	if (!integers() || !edges<float>() || !edges<double>())
		return 1;
	std::uint64_t x = 0xbc96455da44ec9e7ull;
	for (int i = 0; i < 512; ++i)
	{
		x ^= x << 13;
		x ^= x >> 7;
		x ^= x << 17;
		if (!sample(std::bit_cast<double>(x)) || !sample(std::bit_cast<float>(std::uint32_t(x))))
			return 2;
	}
	return 0;
}

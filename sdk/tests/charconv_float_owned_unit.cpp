// SPDX-License-Identifier: Apache-2.0
#include <charconv>
#include <limits>
#include <type_traits>

namespace {
void require(bool condition)
{
	if (!condition) __builtin_trap();
}

bool equals(const char* first, const char* last, const char* expected)
{
	while (first != last && *expected)
		if (*first++ != *expected++) return false;
	return first == last && !*expected;
}

template<class T>
void expect_format(T value, std::chars_format fmt, int precision, const char* expected)
{
	char buf[256];
	for (char& c : buf) c = '#';
	auto r = std::to_chars(buf + 1, buf + sizeof buf - 1, value, fmt, precision);
	require(r.ec == std::errc{});
	require(equals(buf + 1, r.ptr, expected));
	require(buf[0] == '#' && *r.ptr == '#');
}

template<class T>
void roundtrip(T value, std::chars_format fmt)
{
	char buf[1200];
	auto out = std::to_chars(buf, buf + sizeof buf, value, fmt);
	require(out.ec == std::errc{});
	T parsed = T(7);
	auto in = std::from_chars(buf, out.ptr, parsed, fmt);
	require(in.ec == std::errc{} && in.ptr == out.ptr);
	if constexpr (std::is_same_v<T, float>)
		require(__builtin_bit_cast(__UINT32_TYPE__, parsed) == __builtin_bit_cast(__UINT32_TYPE__, value));
	else
		require(__builtin_bit_cast(__UINT64_TYPE__, parsed) == __builtin_bit_cast(__UINT64_TYPE__, value));
}

template<class T>
void parsing_tests()
{
	T value = T(42);
	const char input[] = "-12.5e+2rest";
	auto r = std::from_chars(input, input + sizeof input - 1, value);
	require(r.ec == std::errc{} && r.ptr == input + 8 && value == T(-1250));
	const char fixed[] = "12.5e3";
	r = std::from_chars(fixed, fixed + 6, value, std::chars_format::fixed);
	require(r.ec == std::errc{} && r.ptr == fixed + 4 && value == T(12.5));
	const char incomplete[] = "1.25e+";
	r = std::from_chars(incomplete, incomplete + 6, value, std::chars_format::general);
	require(r.ec == std::errc{} && r.ptr == incomplete + 4 && value == T(1.25));
	r = std::from_chars(incomplete, incomplete + 6, value, std::chars_format::scientific);
	require(r.ec == std::errc::invalid_argument && r.ptr == incomplete && value == T(1.25));
	const char invalid[] = " +2";
	r = std::from_chars(invalid, invalid + 3, value);
	require(r.ec == std::errc::invalid_argument && r.ptr == invalid && value == T(1.25));
	r = std::from_chars(invalid, invalid, value);
	require(r.ec == std::errc::invalid_argument && r.ptr == invalid);
	const char huge[] = "1e999999!";
	r = std::from_chars(huge, huge + 9, value);
	require(r.ec == std::errc::result_out_of_range && r.ptr == huge + 8 && value == T(1.25));
	const char tiny[] = "-1e-999999!";
	r = std::from_chars(tiny, tiny + 11, value);
	require(r.ec == std::errc::result_out_of_range && r.ptr == tiny + 10 && value == T(1.25));
	const char hex[] = "0x1p2";
	r = std::from_chars(hex, hex + 5, value);
	require(r.ec == std::errc{} && r.ptr == hex + 1 && value == T(0));
	r = std::from_chars(hex, hex + 5, value, std::chars_format::hex);
	require(r.ec == std::errc{} && r.ptr == hex + 1 && value == T(0));
	const char raw_hex[] = "1.8p+1!";
	r = std::from_chars(raw_hex, raw_hex + 7, value, std::chars_format::hex);
	require(r.ec == std::errc{} && r.ptr == raw_hex + 6 && value == T(3));
	const char nan[] = "NaN(test_1)!";
	r = std::from_chars(nan, nan + sizeof nan - 1, value);
	require(r.ec == std::errc{} && r.ptr == nan + sizeof nan - 2 && value != value);
	const char inf[] = "-INFINITY!";
	r = std::from_chars(inf, inf + sizeof inf - 1, value);
	require(r.ec == std::errc{} && r.ptr == inf + sizeof inf - 2 && value == -std::numeric_limits<T>::infinity());
}

template<class T>
void formatting_tests()
{
	expect_format(T(12.5), std::chars_format::fixed, 3, "12.500");
	expect_format(T(12.5), std::chars_format::scientific, 2, "1.25e+01");
	expect_format(T(12.5), std::chars_format::general, 3, "12.5");
	expect_format(T(2.5), std::chars_format::fixed, 0, "2");
	expect_format(T(3.5), std::chars_format::fixed, 0, "4");
	expect_format(T(9.5), std::chars_format::scientific, 0, "1e+01");
	expect_format(T(0.125), std::chars_format::fixed, 2, "0.12");
	expect_format(T(0.375), std::chars_format::fixed, 2, "0.38");
	expect_format(T(-0.0), std::chars_format::fixed, 2, "-0.00");
	expect_format(T(1000), std::chars_format::general, 2, "1e+03");
	char buf[8] = {'#','#','#','#','#','#','#','#'};
	auto r = std::to_chars(buf + 1, buf + 3, T(12.5), std::chars_format::fixed, 2);
	require(r.ec == std::errc::value_too_large && r.ptr == buf + 3);
	require(buf[0] == '#' && buf[3] == '#');
	r = std::to_chars(buf, buf, T(1));
	require(r.ec == std::errc::value_too_large && r.ptr == buf);
	r = std::to_chars(buf, buf + 8, T(1), std::chars_format::hex);
	require(r.ec == std::errc{} && equals(buf, r.ptr, "1p+0"));
	r = std::to_chars(buf, buf + 8, T(1), std::chars_format::fixed, 2147483647);
	require(r.ec == std::errc::value_too_large && r.ptr == buf + 8);
	r = std::to_chars(buf, buf + 8, T(1.5));
	require(r.ec == std::errc{} && equals(buf, r.ptr, "1.5"));
	r = std::to_chars(buf, buf + 8, -std::numeric_limits<T>::infinity());
	require(r.ec == std::errc{} && equals(buf, r.ptr, "-inf"));
	const T values[] = {T(0), T(-0.0), T(0.1), T(-1.25), T(100000),
		std::numeric_limits<T>::min(), std::numeric_limits<T>::denorm_min(),
		std::numeric_limits<T>::max(), std::numeric_limits<T>::epsilon()};
	const std::chars_format formats[] = {std::chars_format::general, std::chars_format::fixed,
		std::chars_format::scientific, std::chars_format::hex};
	for (T v : values)
		for (auto fmt : formats) roundtrip(v, fmt);
}
} // namespace

int main()
{
	parsing_tests<float>();
	parsing_tests<double>();
	formatting_tests<float>();
	formatting_tests<double>();
}

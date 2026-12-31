// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <bit>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>
#include "decimal_digits_core.hpp"

// No hosted number conversion, locale, floating environment or allocation.
// The same exact significand is used for std::to_chars and the formatters.
namespace cx::detail::fp {
using std::size_t;
using std::string_view;
using std::uint32_t;
using std::uint64_t;

template<class T>
struct binary
{
	using bits = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
	static_assert((std::is_same_v<T, float> || std::is_same_v<T, double>) && std::numeric_limits<T>::is_iec559 &&
				  std::numeric_limits<T>::radix == 2);
	// Avoid emitting addressable COMDAT data in every string consumer.
	static constexpr int fraction() { return std::numeric_limits<T>::digits - 1; }
	static constexpr int bias() { return std::numeric_limits<T>::max_exponent - 1; }
	static constexpr bits implicit() { return bits(1) << fraction(); }
	static constexpr bits sign() { return bits(1) << (8 * sizeof(T) - 1); }
	static constexpr bits infinity() { return sign() - implicit(); }
	bits raw;
	constexpr explicit binary(T value) : raw(std::bit_cast<bits>(value)) {}
	constexpr bool negative() const { return (raw & sign()) != 0; }
	constexpr bits magnitude() const { return raw & ~sign(); }
	constexpr int exponent() const { return int(magnitude() >> fraction()); }
	constexpr bool finite() const { return magnitude() < infinity(); }
	constexpr uint64_t mantissa() const { return (raw & (implicit() - 1)) | (exponent() ? implicit() : 0); }
	constexpr int scale() const { return (exponent() ? exponent() : 1) - bias() - fraction(); }
};

template<size_t Capacity>
constexpr int compare(const digits<21>& candidate, const digits<Capacity>& limit)
{
	if (candidate.point != limit.point)
		return candidate.point - limit.point;
	for (int i = 0; i < candidate.count && i < limit.count; ++i)
		if (candidate.text[i] != limit.text[i])
			return candidate.text[i] - limit.text[i];
	return candidate.count - limit.count;
}

// Intersect the decimal grid at each precision with the exact rounding
// interval. At powers of two the lower half-interval can be smaller. Check
// both neighbors, preferring nearest-even when both round-trip.
template<size_t Capacity>
constexpr int shortest(const digits<Capacity>& exact, uint64_t m, int scale, bool close, int max_digits)
{
	if (exact.count == 1)
		return 1;
	digits<Capacity> lower, upper;
	// Build the two exact midpoints in quarter-ULPs. For x87, 4*m can
	// have 66 bits. Subtracting the lower offset borrows on a zero low word.
	const uint64_t low = m << 2;
	const uint32_t high = uint32_t(m >> 62);
	expand_binary(lower, low - (close ? 1 : 2), scale - 2, high - (low == 0));
	expand_binary(upper, low + 2, scale - 2, high);
	bool even = (m & 1) == 0;
	for (int i = 1; i < exact.count && i <= max_digits; ++i)
	{
		bool round_up = exact.up(i);
		for (int alt = 0; alt < 2; ++alt)
		{
			bool raised = round_up != bool(alt);
			digits<21> sample;
			sample.point = exact.point;
			for (int j = 0; j < i; ++j)
				sample.text[j] = exact.text[j];
			sample.cut(i, raised);
			int inside = raised ? -compare(sample, upper) : compare(sample, lower);
			if (inside > 0 || (!inside && even))
				return raised ? -i : i;
		}
	}
	return exact.count;
}

constexpr int exp_length(int value, bool decimal = true)
{
	int u = value < 0 ? -value : value;
	return 2 + (u >= 1000 ? 4 : u >= 100 ? 3 : (u >= 10 || decimal) ? 2 : 1);
}

template<class Out>
constexpr void zeros(Out& out, size_t count)
{
	constexpr string_view block = "0000000000000000000000000000000000000000000000000000000000000000";
	while (count >= block.size())
	{
		out(block);
		count -= block.size();
	}
	if (count)
		out(block.substr(0, count));
}

// The selected string owner needs only the spelling, not the public
// charconv result or error types. Accept both this private style and
// std::chars_format by their enumerators without coupling enum values.
enum class decimal_style { shortest, fixed, scientific, general, hex };

// Keep long runs of zeros implicit, even for caller-selected precision.
template<size_t Capacity>
struct basic_representation
{
	digits<Capacity> mant;
	int exponent = 0;
	size_t places = 0;
	char mark = 0;
	bool special = false, alternate = false, negative = false;

	constexpr size_t length() const
	{
		return size_t(mant.point > 0 ? mant.point : 1) + places + (places != 0 || alternate) +
			(mark ? exp_length(exponent, mark == 'e' || mark == 'E') : 0);
	}

	template<class Out>
	constexpr void emit(Out& out) const
	{
		int point = mant.point;
		int actual = point < mant.count ? point : mant.count;
		if (point <= 0)
			out("0");
		else
		{
			out(string_view(mant.text, size_t(actual)));
			zeros(out, size_t(point - actual));
		}
		if (places || alternate)
			out(".");
		if (places)
		{
			size_t leading = point < 0 ? size_t(-point) : 0;
			if (leading > places)
				leading = places;
			zeros(out, leading);
			int begin = point < 0 ? 0 : actual;
			size_t size = size_t(mant.count - begin);
			if (size > places - leading)
				size = places - leading;
			if (size)
				out(string_view(mant.text + begin, size));
			zeros(out, places - leading - size);
		}
		if (mark)
		{
			char text[6];
			size_t i = sizeof text;
			int u = exponent < 0 ? -exponent : exponent;
			do
			{
				text[--i] = char('0' + u % 10);
				u /= 10;
			} while (u);
			if ((mark == 'e' || mark == 'E') && i == sizeof(text) - 1)
				text[--i] = '0';
			text[--i] = exponent < 0 ? '-' : '+';
			text[--i] = mark;
			out(string_view(text + i, sizeof(text) - i));
		}
	}

	template<class T>
	constexpr void hex(binary<T> x, int precision, bool upper)
	{
		auto m = x.mantissa();
		constexpr int fraction = binary<T>::fraction();
		mark = upper ? 'P' : 'p';
		exponent = m ? x.scale() + fraction : 0;
		if (precision < 0 && m && m < binary<T>::implicit())
		{
			const int shift = fraction + 1 - int(std::bit_width(m));
			exponent -= shift;
			m <<= shift;
		}
		int n = (fraction + 3) / 4;
		m <<= n * 4 - fraction;
		if (precision >= 0 && precision < n)
		{
			const int shift = (n - precision) * 4;
			const uint64_t half = uint64_t(1) << (shift - 1);
			const uint64_t tail = m & ((half << 1) - 1);
			m >>= shift;
			if (tail > half || (tail == half && (m & 1)))
				++m;
			n = precision;
		}
		const char* alphabet = upper ? "0123456789ABCDEF" : "0123456789abcdef";
		for (int i = n; i >= 0; --i)
		{
			mant.text[i] = alphabet[m & 15];
			m >>= 4;
		}
		mant.count = n + 1;
		mant.trim();
		places = precision >= 0 ? size_t(precision) : size_t(mant.count - 1);
	}

	template<class T,class Format=decimal_style>
	constexpr basic_representation(T value, Format style = {}, int precision = -1, bool upper = false,
							 bool alt = false)
		: alternate(alt)
	{
		using fmt = Format;
		uint64_t m;
		int scale, max_digits;
		bool close, nan;
		if constexpr (Capacity == 11520)
		{
			// Selected x87 supplies the ten meaningful bytes, including
			// the explicit integer bit. There is no conversion to double.
			const int exponent = value.sign_exponent & 0x7fff;
			negative = (value.sign_exponent & 0x8000) != 0;
			m = value.significand;
			constexpr uint64_t integer_bit = uint64_t(1) << 63;
			special = exponent == 0x7fff;
			nan = m != integer_bit;
			close = exponent > 1 && m == integer_bit;
			scale = (exponent ? exponent : 1) - 16383 - 63;
			max_digits = 21;
		}
		else
		{
			binary<T> x(value);
			negative = x.negative();
			special = !x.finite();
			nan = x.magnitude() > x.infinity();
			if (!special && style == fmt::hex)
			{
				hex(x, precision, upper);
				return;
			}
			m = x.mantissa();
			close = x.exponent() > 1 && m == binary<T>::implicit();
			scale = x.scale();
			max_digits = std::numeric_limits<T>::max_digits10;
		}
		if (special)
		{
			const char* label = nan ? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
			alternate = false;
			mant.point = mant.count = 3;
			for (int i = 0; i < 3; ++i)
				mant.text[i] = label[i];
			return;
		}
		expand_binary(mant, m, scale);
		bool scientific = style == fmt::scientific;
		if (precision < 0)
		{
			int keep = shortest(mant, m, scale, close, max_digits);
			int n = keep < 0 ? -keep : keep;
			int point = mant.point;
			if (keep < 0)
			{
				while (n && mant.text[n - 1] == '9')
					--n;
				if (!n)
				{
					++point;
					n = 1;
				}
			}
			else
				while (n > 1 && mant.text[n - 1] == '0')
					--n;
			if (style == fmt::general)
				scientific = point <= -4 || point > 6;
			else if (style == fmt{})
			{
#if __cpp_lib_to_chars >= 202606L
				if constexpr (Capacity == 792)
				{
					const binary<T> x(value);
					constexpr auto min = binary<T>(T(1e-4)).magnitude();
					constexpr auto max = binary<T>(sizeof(T) == 4 ? T(1e7) : T(1e16)).magnitude();
					scientific = x.magnitude() < min || x.magnitude() >= max;
				}
				else
#endif
				{
					const auto sl = n + (n != 1) + exp_length(point - 1);
					const auto fl = mant.point >= mant.count ? mant.point
						: point <= 0                         ? 2 - point + n
						: point >= n                         ? point
															 : 1 + n;
					scientific = sl < fl;
				}
			}
			// For an integer printed in fixed notation all integer digits
			// are required anyway. Its exact expansion is the closest.
			if (scientific || mant.point < mant.count)
				mant.cut(keep < 0 ? -keep : keep, keep < 0);
		}
		else if (style == fmt::fixed)
		{
			mant.round(static_cast<long long>(mant.point) + precision);
		}
		else if (scientific)
		{
			mant.round(static_cast<long long>(precision) + 1);
		}
		else
		{
			if (!precision)
				precision = 1;
			mant.round(precision);
			scientific = mant.point <= -4 || mant.point > precision;
		}
		if (scientific)
		{
			exponent = mant.point - 1;
			mant.point = 1;
			mark = upper ? 'E' : 'e';
		}
		if (precision >= 0 && (style == fmt::fixed || style == fmt::scientific))
			places = size_t(precision);
		else if (alternate && style == fmt::general && precision >= 0)
			places = size_t(static_cast<long long>(precision) - mant.point);
		else if (mant.count > mant.point)
			places = size_t(mant.count - mant.point);
	}
};

using representation = basic_representation<792>;
using extended_representation = basic_representation<11520>;

} // namespace cx::detail::fp

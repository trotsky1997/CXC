// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <bit>
#include <charconv>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>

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
	static constexpr int fraction = std::numeric_limits<T>::digits - 1;
	static constexpr int bias = std::numeric_limits<T>::max_exponent - 1;
	static constexpr bits implicit = bits(1) << fraction;
	static constexpr bits sign = bits(1) << (8 * sizeof(T) - 1);
	static constexpr bits infinity = sign - implicit;
	bits raw;
	constexpr explicit binary(T value) : raw(std::bit_cast<bits>(value)) {}
	constexpr bool negative() const { return (raw & sign) != 0; }
	constexpr bits magnitude() const { return raw & ~sign; }
	constexpr int exponent() const { return int(magnitude() >> fraction); }
	constexpr bool finite() const { return magnitude() < infinity; }
	constexpr uint64_t mantissa() const { return (raw & (implicit - 1)) | (exponent() ? implicit : 0); }
	constexpr int scale() const { return (exponent() ? exponent() : 1) - bias - fraction; }
};

template<size_t Capacity>
struct digits
{
	// Significant decimal digits without leading or trailing zeros.
	// The radix point follows 'point' digits, including implicit padding.
	char text[Capacity]{ '0' };
	int count = 1, point = 1;

	constexpr void trim()
	{
		while (count > 1 && text[count - 1] == '0')
			--count;
	}
	constexpr bool up(int n) const
	{
		return text[n] > '5' || (text[n] == '5' && (count > n + 1 || (n && ((text[n - 1] - '0') & 1))));
	}
	constexpr void cut(int n, bool increase)
	{
		count = n;
		if (increase)
		{
			while (count > 0 && text[count - 1] == '9')
				--count;
			if (count == 0)
			{
				text[0] = '1';
				count = 1;
				++point;
			}
			else
				++text[count - 1];
		}
		else if (!count)
		{
			count = point = 1;
			text[0] = '0';
		}
		trim();
	}
	constexpr void round(long long n)
	{
		if (n < 0)
			cut(0, false);
		else if (n < count)
			cut(int(n), up(int(n)));
	}
};

// A binary64 midpoint needs at most 55 significand bits times 5^1076,
// fewer than 771 decimal digits. Use base 10^9 and bounded 64-bit products.
using full = digits<792>;
constexpr void expand(full& out, uint64_t m, int power)
{
	if (!m)
		return;
	if (power < 0)
	{
		auto shift = std::countr_zero(m);
		if (shift > -power)
			shift = -power;
		m >>= shift;
		power += shift;
	}
	constexpr uint32_t base = 1000000000;
	uint32_t limb[88]{};
	int used = 0;
	while (m)
	{
		limb[used++] = uint32_t(m % base);
		m /= base;
	}
	const int decimals = power < 0 ? -power : 0;
	while (power)
	{
		uint32_t factor;
		if (power >= 29)
		{
			factor = 1u << 29;
			power -= 29;
		}
		else if (power > 0)
		{
			factor = 1u << power;
			power = 0;
		}
		else if (power <= -12)
		{
			factor = 244140625;
			power += 12;
		}
		else
		{
			factor = 1;
			while (power < 0)
			{
				factor *= 5;
				++power;
			}
		}
		uint64_t carry = 0;
		for (int i = 0; i < used; ++i)
		{
			uint64_t value = uint64_t(limb[i]) * factor + carry;
			limb[i] = uint32_t(value % base);
			carry = value / base;
		}
		if (carry)
			limb[used++] = uint32_t(carry);
	}
	int n = 0;
	for (int i = used; i--;)
	{
		uint32_t value = limb[i], divisor = 100000000;
		if (!n)
			while (value < divisor)
				divisor /= 10;
		while (divisor)
		{
			out.text[n++] = char('0' + value / divisor);
			value %= divisor;
			divisor /= 10;
		}
	}
	out.count = n;
	out.point = n - decimals;
	out.trim();
}

constexpr int compare(const digits<20>& candidate, const full& limit)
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
template<class T>
constexpr int shortest(const full& exact, binary<T> x)
{
	if (exact.count == 1)
		return 1;
	auto m = x.mantissa();
	bool close = x.exponent() > 1 && m == binary<T>::implicit;
	full lower, upper;
	expand(lower, 4 * m - (close ? 1 : 2), x.scale() - 2);
	expand(upper, 4 * m + 2, x.scale() - 2);
	bool even = (m & 1) == 0;
	for (int i = 1; i < exact.count && i <= std::numeric_limits<T>::max_digits10; ++i)
	{
		bool round_up = exact.up(i);
		for (int alt = 0; alt < 2; ++alt)
		{
			bool raised = round_up != bool(alt);
			digits<20> sample;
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

// Keep long runs of zeros implicit, even for caller-selected precision.
struct representation
{
	full mant;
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
		constexpr int fraction = binary<T>::fraction;
		mark = upper ? 'P' : 'p';
		exponent = m ? x.scale() + fraction : 0;
		if (precision < 0 && m && m < binary<T>::implicit)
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

	template<class T>
	constexpr representation(T value, std::chars_format style = {}, int precision = -1, bool upper = false,
							 bool alt = false)
		: alternate(alt)
	{
		using fmt = std::chars_format;
		binary<T> x(value);
		negative = x.negative();
		if (!x.finite())
		{
			const char* label = x.magnitude() > x.infinity ? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
			special = true;
			alternate = false;
			mant.point = mant.count = 3;
			for (int i = 0; i < 3; ++i)
				mant.text[i] = label[i];
			return;
		}
		if (style == fmt::hex)
		{
			hex(x, precision, upper);
			return;
		}
		expand(mant, x.mantissa(), x.scale());
		bool scientific = style == fmt::scientific;
		if (precision < 0)
		{
			int keep = shortest(mant, x);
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
				constexpr auto min = binary<T>(T(1e-4)).magnitude();
				constexpr auto max = binary<T>(sizeof(T) == 4 ? T(1e7) : T(1e16)).magnitude();
				scientific = x.magnitude() < min || x.magnitude() >= max;
#else
				const auto sl = n + (n != 1) + exp_length(point - 1);
				const auto fl = mant.point >= mant.count ? mant.point
					: point <= 0                         ? 2 - point + n
					: point >= n                         ? point
														 : 1 + n;
				scientific = sl < fl;
#endif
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
	constexpr int lowest = 1 - info::bias;
	if (exponent > info::bias || exponent < lowest - info::fraction - 1)
		return false;
	int n = info::fraction + 1;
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
	const bits encoded = (bits(exponent - lowest) << info::fraction) + mantissa;
	if (encoded >= info::infinity)
		return false;
	output = std::bit_cast<T>(bits(encoded | (negative ? info::sign : 0)));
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
	const bits sign = negative ? info::sign : 0;
	if (consume_word(p, last, "inf"))
	{
		consume_word(p, last, "inity");
		output = std::bit_cast<T>(bits(sign | info::infinity));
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
		output = std::bit_cast<T>(bits(sign | info::infinity | (info::implicit >> 1)));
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

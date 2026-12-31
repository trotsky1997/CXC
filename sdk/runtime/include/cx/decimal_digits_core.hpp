// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>

// Shared exact allocation-free binary significand expansion/decimal rounding.
// Callers provide the finite binary significand and exponent (binary64,
// its adjacent midpoint, or x87). No locale or floating environment is consulted.
namespace cx::detail::fp {
using std::size_t;
using std::uint32_t;
using std::uint64_t;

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
// An x87 value needs at most 64 significand bits times 5^16445
// (11514 digits) or times 2^16320 (4933 digits). Its midpoint needs
// at most 66 bits times 5^16447 (11516 digits). Only x87 callers
// pay for this larger scratch space.
using x87_full = digits<11520>;

template<size_t Capacity>
constexpr void expand_binary(digits<Capacity>& out, uint64_t m, int power, uint32_t high = 0)
{
	static_assert(Capacity == 792 || Capacity == 11520);
	if (!m && !high)
		return;
	if (power < 0 && !high)
	{
		// The same factor-of-two removal without an ambient <bit> API.
		int shift = 0;
		while (shift < -power && (m & 1) == 0)
		{
			m >>= 1;
			++shift;
		}
		power += shift;
	}
	constexpr uint32_t base = 1000000000;
	uint32_t limb[Capacity / 9]{};
	int used = 0;
	// An x87 midpoint may carry two more bits. Peel off one base-10^9
	// limb by long division in base 2^32, keeping each partial dividend
	// below 10^9 * 2^32. The remaining quotient fits in 64 bits.
	if (high)
	{
		if (Capacity != 11520 || high > 3)
			__builtin_trap();
		const uint64_t prefix = (uint64_t(high) << 32) | (m >> 32);
		const uint64_t tail = ((prefix % base) << 32) | uint32_t(m);
		limb[used++] = uint32_t(tail % base);
		m = ((prefix / base) << 32) + tail / base;
	}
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

constexpr void expand(full& out, uint64_t m, int power)
{
	expand_binary(out, m, power);
}

constexpr void expand_x87(x87_full& out, uint64_t m, int power)
{
	expand_binary(out, m, power);
}

} // namespace cx::detail::fp

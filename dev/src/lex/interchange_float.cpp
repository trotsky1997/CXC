#include "lex/interchange_float.h"
#include "lex/interchange_word_shift.h"
#include "lex/extended_float.h"

#include <cstddef>
#include <vector>
#include <utility>
#if __LDBL_MANT_DIG__ != 64
#include <cmath>
#include <cstring>
#endif

#include "preprocess/lexer/char_classes.h"

const InterchangeFormat kBinary16 = { 11, 15 };
const InterchangeFormat kBinary128 = { 113, 16383 };
const InterchangeFormat kBFloat16 = { 8, 127 };
const InterchangeFormat kExtended80 = { 64, 16383 };

namespace {

// A nonnegative integer in 32-bit words, least significant first, with no
// leading zero word (zero is empty). A literal's kept digits and scale are
// bounded (ScanInterchangeValue), so its values are too.
typedef std::vector<uint32_t> Big;

void Trim(Big& a)
{
	while (!a.empty() && a.back() == 0)
		a.pop_back();
}

void MultiplyAdd(Big& a, uint32_t factor, uint32_t addend)
{
	uint64_t carry = addend;
	for (uint32_t& word : a)
	{
		const uint64_t product = static_cast<uint64_t>(word) * factor + carry;
		word = static_cast<uint32_t>(product);
		carry = product >> 32;
	}
	if (carry != 0)
		a.push_back(static_cast<uint32_t>(carry));
}

void MultiplyPowerOfTen(Big& a, int64_t count)
{
	for (; count >= 9; count -= 9)
		MultiplyAdd(a, 1000000000u, 0);
	uint32_t factor = 1;
	while (count-- > 0)
		factor *= 10;
	MultiplyAdd(a, factor, 0);
}

void ShiftLeft(Big& a, int64_t bits)
{
	cxc::lex::detail::ShiftInterchangeWordsLeft(a, bits);
}

void ShiftRightOne(Big& a)
{
	for (size_t i = 0; i < a.size(); ++i)
		a[i] = (a[i] >> 1) | (i + 1 < a.size() ? a[i + 1] << 31 : 0u);
	Trim(a);
}

int64_t BitLength(const Big& a)
{
	if (a.empty())
		return 0;
	int64_t bits = 32 * static_cast<int64_t>(a.size() - 1);
	for (uint32_t top = a.back(); top != 0; top >>= 1)
		++bits;
	return bits;
}

int Compare(const Big& a, const Big& b)
{
	if (a.size() != b.size())
		return a.size() < b.size() ? -1 : 1;
	for (size_t i = a.size(); i-- > 0;)
	{
		if (a[i] != b[i])
			return a[i] < b[i] ? -1 : 1;
	}
	return 0;
}

// a -= b, with a >= b.
void Subtract(Big& a, const Big& b)
{
	uint32_t borrow = 0;
	for (size_t i = 0; i < a.size(); ++i)
	{
		const uint64_t subtrahend = static_cast<uint64_t>(i < b.size() ? b[i] : 0u) + borrow;
		borrow = a[i] < subtrahend ? 1u : 0u;
		a[i] = static_cast<uint32_t>(
			(static_cast<uint64_t>(a[i]) + (static_cast<uint64_t>(borrow) << 32)) - subtrahend);
	}
	Trim(a);
}

// A 128-bit significand or encoding.
struct Wide
{
	uint64_t low;
	uint64_t high;

	void set(unsigned bit)
	{
		if (bit < 64)
			low |= uint64_t(1) << bit;
		else
			high |= uint64_t(1) << (bit - 64);
	}
	bool test(unsigned bit) const { return bit < 64 ? ((low >> bit) & 1) != 0 : ((high >> (bit - 64)) & 1) != 0; }
};

// The format's bits of the value num / den * 2^shift (positive), rounded
// to nearest, ties to even; false if it overflows to infinity.
bool RoundToFormat(
	const Big& num, const Big& den, int64_t shift, const InterchangeFormat& format, uint64_t& low, uint64_t& high)
{
	const int64_t p = format.precision;
	const int64_t emax = format.max_exponent;
	const int64_t emin = 1 - emax;

	// e = floor(log2(value)): 2^(t-1) < num/den < 2^(t+1).
	const int64_t t = BitLength(num) - BitLength(den);
	bool at_least = false;
	if (t >= 0)
	{
		Big scaled = den;
		ShiftLeft(scaled, t);
		at_least = Compare(num, scaled) >= 0;
	}
	else
	{
		Big scaled = num;
		ShiftLeft(scaled, -t);
		at_least = Compare(scaled, den) >= 0;
	}
	const int64_t e = (at_least ? t : t - 1) + shift;

	// The significand M = value / 2^q with q the quantum of the value's
	// binade (of the subnormal range below emin), M < 2^p, rounded to
	// nearest, ties to even, by the remainder of the division.
	int64_t q = (e > emin ? e : emin) - (p - 1);
	Big n = num;
	Big d = den;
	if (shift - q >= 0)
		ShiftLeft(n, shift - q);
	else
		ShiftLeft(d, q - shift);
	const Big divisor = d;
	ShiftLeft(d, p);
	Wide m = { 0, 0 };
	for (int64_t bit = p; bit >= 0; --bit)
	{
		if (Compare(n, d) >= 0)
		{
			Subtract(n, d);
			m.set(static_cast<unsigned>(bit));
		}
		ShiftRightOne(d);
	}
	ShiftLeft(n, 1);
	const int half = Compare(n, divisor);
	if (half > 0 || (half == 0 && (m.low & 1) != 0))
	{
		if (++m.low == 0)
			++m.high;
	}
	if (m.test(static_cast<unsigned>(p)))
	{
		m.low = (m.low >> 1) | (m.high << 63);
		m.high >>= 1;
		++q;
	}
	const bool normal = m.test(static_cast<unsigned>(p - 1));
	const int64_t biased = normal ? q + (p - 1) + emax : 0;
	if (biased >= 2 * emax + 1)
		return false;

	// sign 0, the biased exponent, then the fraction (M without its
	// hidden bit).
	const unsigned fraction = static_cast<unsigned>(p - 1);
	if (p == 64)
	{
		low = m.low;
		high = static_cast<uint64_t>(biased);
		return true;
	}
	if (fraction < 64)
	{
		low = (m.low & ((uint64_t(1) << fraction) - 1)) | (static_cast<uint64_t>(biased) << fraction);
		high = 0;
	}
	else
	{
		low = m.low;
		high = (m.high & ((uint64_t(1) << (fraction - 64)) - 1)) | (static_cast<uint64_t>(biased) << (fraction - 64));
	}
	return true;
}

// Sets the format's sign bit.
void Negate(const InterchangeFormat& format, uint64_t& low, uint64_t& high)
{
	unsigned exponent = static_cast<unsigned>(format.max_exponent), exponent_bits = 1;
	for (; exponent; exponent >>= 1)
		++exponent_bits;
	const unsigned sign = format.precision == 64 ? 79 : format.precision - 1 + exponent_bits;
	if (sign < 64)
		low |= uint64_t(1) << sign;
	else
		high |= uint64_t(1) << (sign - 64);
}

} // namespace

bool RoundInterchangeValue(bool negative, uint64_t magnitude_low, uint64_t magnitude_high, int64_t exponent,
	const InterchangeFormat& format, uint64_t& low, uint64_t& high)
{
	low = high = 0;
	Big num;
	num.push_back(static_cast<uint32_t>(magnitude_low));
	num.push_back(static_cast<uint32_t>(magnitude_low >> 32));
	num.push_back(static_cast<uint32_t>(magnitude_high));
	num.push_back(static_cast<uint32_t>(magnitude_high >> 32));
	Trim(num);
	if (!num.empty())
	{
		// Beyond the largest finite value, or below half the least
		// subnormal (zero), without dividing.
		const int64_t top = BitLength(num) + exponent;
		if (top - 1 >= format.max_exponent + 1)
			return false;
		if (top >= (1 - format.max_exponent) - static_cast<int64_t>(format.precision) &&
			!RoundToFormat(num, Big(1, 1u), exponent, format, low, high))
			return false;
	}
	if (negative)
		Negate(format, low, high);
	return true;
}

bool ScanInterchangeValue(
	const char* text, uint32_t length, const InterchangeFormat& format, uint64_t& low, uint64_t& high)
{
	// The value is digits * base^exponent (base 10, or 2 for a hexadecimal
	// spelling, each of whose fraction digits scales by 2^-4).
	low = high = 0;
	const bool hex = length >= 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X');
	const int64_t p = format.precision;
	const int64_t emax = format.max_exponent;
	const int64_t emin = 1 - emax;
	// Significant digits past the most a value halfway between two of the
	// format's values has (the significand's decimal digits and the least
	// subnormal's fraction digits: 11566 for binary128, 23 for binary16;
	// p + 1 bits for a hexadecimal spelling) decide the rounding only by
	// being nonzero: they are dropped, a nonzero one leaving a digit 1 below
	// the kept ones, so the scan stays linear in the spelling's length.
	const int64_t kept = hex ? (p + 3) / 4 + 2 : (p * 30103 + (emax - 1 + p) * 69897) / 100000 + 3;
	const uint32_t base = hex ? 16 : 10;
	const int64_t step = hex ? 4 : 1;
	// Digits are accumulated a word at a time (9 decimal, 7 hexadecimal).
	const uint32_t chunk_limit = hex ? 7 : 9;
	uint32_t pos = hex ? 2 : 0;
	Big digits;
	int64_t exponent = 0;
	int64_t significant = 0;
	bool point = false;
	bool sticky = false;
	uint32_t chunk = 0;
	uint32_t chunk_digits = 0;
	uint32_t chunk_scale = 1;
	for (; pos < length; ++pos)
	{
		const char c = text[pos];
		if (c == '.')
		{
			point = true;
			continue;
		}
		uint32_t value = 0;
		if (IsAsciiDigit(c))
			value = static_cast<uint32_t>(c - '0');
		else if (hex && IsHexDigit(c))
			value = static_cast<uint32_t>((c | 0x20) - 'a' + 10);
		else
			break;
		if (significant >= kept)
		{
			// Dropped: an integer digit still scales the kept ones.
			sticky = sticky || value != 0;
			if (!point)
				exponent += step;
			continue;
		}
		if (point)
			exponent -= step;
		if (significant == 0 && value == 0)
			continue;
		chunk = chunk * base + value;
		chunk_scale *= base;
		++significant;
		if (++chunk_digits == chunk_limit)
		{
			MultiplyAdd(digits, chunk_scale, chunk);
			chunk = chunk_digits = 0;
			chunk_scale = 1;
		}
	}
	if (chunk_digits != 0)
		MultiplyAdd(digits, chunk_scale, chunk);
	if (sticky)
	{
		MultiplyAdd(digits, base, 1);
		exponent -= step;
		++significant;
	}
	if (pos < length && (text[pos] == 'e' || text[pos] == 'E' || text[pos] == 'p' || text[pos] == 'P'))
	{
		++pos;
		bool negative = false;
		if (pos < length && (text[pos] == '+' || text[pos] == '-'))
			negative = text[pos++] == '-';
		int64_t written = 0;
		for (; pos < length && IsAsciiDigit(text[pos]); ++pos)
		{
			if (written < 1000000000)
				written = written * 10 + (text[pos] - '0');
		}
		exponent += negative ? -written : written;
	}
	if (digits.empty())
		return true;

	// Values certainly beyond the largest finite one overflow; values below
	// half the least subnormal round to zero. Bounds use log2(10) between
	// 3.3219 and 3.3220; a decimal value lies in [10^(m-1), 10^m).
	if (hex)
	{
		const int64_t top = BitLength(digits) + exponent;
		if (top - 1 >= emax + 1)
			return false;
		if (top < emin - p)
			return true;
	}
	else
	{
		const int64_t m = significant + exponent;
		if ((m - 1) * 33219 >= (emax + 1) * 10000)
			return false;
		if (m * 33220 < (emin - p) * 10000)
			return true;
	}

	// value = num / den * 2^shift.
	Big num = digits;
	Big den(1, 1u);
	int64_t shift = 0;
	if (hex)
		shift = exponent;
	else if (exponent >= 0)
		MultiplyPowerOfTen(num, exponent);
	else
		MultiplyPowerOfTen(den, -exponent);

	return RoundToFormat(num, den, shift, format, low, high);
}

#if __LDBL_MANT_DIG__ == 53
namespace {
constexpr uint64_t kDoubleSign = uint64_t(1) << 63;
constexpr uint64_t kDoubleInfinity = uint64_t(0x7ff) << 52;
constexpr uint64_t kDoubleFraction = (uint64_t(1) << 52) - 1;
constexpr uint64_t kExtendedInteger = uint64_t(1) << 63;
constexpr int kExtendedBias = 16383;
constexpr InterchangeFormat kBinary64 = { 53, 1023 };
}

long double LoadExtended80(const unsigned char* bytes)
{
	static_assert(sizeof(long double) == 8, "binary64 host");
	uint64_t significand;
	uint16_t sign_exponent;
	std::memcpy(&significand, bytes, 8);
	std::memcpy(&sign_exponent, bytes + 8, 2);
	const bool negative = (sign_exponent & 0x8000) != 0;
	const unsigned exponent = sign_exponent & 0x7fff;
	const uint64_t sign = negative ? kDoubleSign : 0;
	uint64_t result = sign;
	if (exponent == 0x7fff)
	{
		const auto payload = significand & ~kExtendedInteger;
		uint64_t fraction = payload >> 11;
		if (payload != 0 && fraction == 0)
			fraction = 1;
		result |= kDoubleInfinity | fraction;
	}
	else if (significand != 0)
	{
		uint64_t high = 0;
		const int scale = static_cast<int>(exponent ? exponent : 1) - kExtendedBias - 63;
		if (!RoundInterchangeValue(negative, significand, 0, scale, kBinary64, result, high))
			result = sign | kDoubleInfinity;
	}
	long double value;
	std::memcpy(&value, &result, 8);
	return value;
}

void StoreExtended80(long double value, unsigned char* bytes)
{
	uint64_t bits;
	std::memcpy(&bits, &value, 8);
	const unsigned exponent = (bits >> 52) & 0x7ff;
	const uint64_t fraction = bits & kDoubleFraction;
	uint16_t sign_exponent = bits & kDoubleSign ? 0x8000 : 0;
	uint64_t significand = 0;
	if (exponent == 0x7ff)
	{
		sign_exponent |= 0x7fff;
		significand = kExtendedInteger | (fraction << 11);
	}
	else if (exponent != 0)
	{
		sign_exponent |= exponent + kExtendedBias - 1023;
		significand = kExtendedInteger | (fraction << 11);
	}
	else if (fraction != 0)
	{
		const unsigned shift = static_cast<unsigned>(__builtin_clzll(fraction));
		sign_exponent |= kExtendedBias - 1074 + 63 - shift;
		significand = fraction << shift;
	}
	std::memset(bytes, 0, 16);
	std::memcpy(bytes, &significand, 8);
	std::memcpy(bytes + 8, &sign_exponent, 2);
}
#endif

#if __LDBL_MANT_DIG__ == 113
namespace {
using ExtendedWide = unsigned __int128;
const uint64_t kExtendedInteger = uint64_t(1) << 63;

long double ExtendedBits(uint64_t low, uint64_t high)
{
	unsigned char bytes[16] = {};
	std::memcpy(bytes, &low, 8);
	std::memcpy(bytes + 8, &high, 8);
	return LoadExtended80(bytes);
}

long double ExtendedRounded(bool negative, ExtendedWide magnitude, int64_t exponent)
{
	uint64_t low = 0, high = 0;
	if (!RoundInterchangeValue(negative, static_cast<uint64_t>(magnitude), static_cast<uint64_t>(magnitude >> 64),
			exponent, kExtended80, low, high))
	{
		low = kExtendedInteger;
		high = (negative ? 0x8000 : 0) | 0x7fff;
	}
	return ExtendedBits(low, high);
}

ExtendedWide ExtendedShiftJam(ExtendedWide value, unsigned shift)
{
	if (shift == 0)
		return value;
	if (shift >= 128)
		return value != 0;
	return (value >> shift) | ((value & ((ExtendedWide(1) << shift) - 1)) != 0);
}

long double ExtendedNaN(long double left, long double right)
{
	uint64_t significand[2];
	uint16_t exponent[2];
	bool nan[2];
	unsigned char bytes[16];
	for (unsigned i = 0; i != 2; ++i)
	{
		StoreExtended80(i == 0 ? left : right, bytes);
		std::memcpy(&significand[i], bytes, 8);
		std::memcpy(&exponent[i], bytes + 8, 2);
		nan[i] = (exponent[i] & 0x7fff) == 0x7fff && (significand[i] << 1) != 0;
	}
	// x87 prefers a quiet NaN, then the greater significand; equal
	// significands of opposite signs produce the positive NaN.
	unsigned chosen = !nan[0]              ? 1
		: !nan[1]                          ? 0
		: significand[0] != significand[1] ? (significand[1] > significand[0] ? 1 : 0)
		: exponent[1] < exponent[0]        ? 1
										   : 0;
	return ExtendedBits(significand[chosen] | (kExtendedInteger >> 1), exponent[chosen]);
}
} // namespace

long double LoadExtended80(const unsigned char* bytes)
{
	static_assert(sizeof(long double) == 16 && __LDBL_MANT_DIG__ == 113, "binary128 host");
	uint64_t significand = 0;
	uint16_t sign_exponent = 0;
	std::memcpy(&significand, bytes, 8);
	std::memcpy(&sign_exponent, bytes + 8, 2);
	const uint64_t low = significand << 49;
	const uint64_t high = (uint64_t(sign_exponent) << 48) | ((significand & ~kExtendedInteger) >> 15);
	unsigned char host[16];
	std::memcpy(host, &low, 8);
	std::memcpy(host + 8, &high, 8);
	long double result;
	std::memcpy(&result, host, 16);
	return result;
}

void StoreExtended80(long double value, unsigned char* bytes)
{
	uint64_t low = 0, high = 0;
	unsigned char host[16];
	std::memcpy(host, &value, 16);
	std::memcpy(&low, host, 8);
	std::memcpy(&high, host + 8, 8);
	const bool negative = (high >> 63) != 0;
	const unsigned exponent = (high >> 48) & 0x7fff;
	ExtendedWide magnitude = (ExtendedWide(high & 0xffffffffffffull) << 64) | low;
	if (exponent == 0x7fff)
	{
		low = kExtendedInteger | static_cast<uint64_t>(magnitude >> 49);
		if (magnitude != 0 && low == kExtendedInteger)
			low |= kExtendedInteger >> 1;
		high = (negative ? 0x8000 : 0) | 0x7fff;
	}
	else
	{
		if (exponent != 0)
			magnitude |= ExtendedWide(1) << 112;
		if (!RoundInterchangeValue(negative, static_cast<uint64_t>(magnitude), static_cast<uint64_t>(magnitude >> 64),
				(exponent ? int64_t(exponent) : 1) - 16383 - 112, kExtended80, low, high))
		{
			low = kExtendedInteger;
			high = (negative ? 0x8000 : 0) | 0x7fff;
		}
	}
	std::memset(bytes, 0, 16);
	std::memcpy(bytes, &low, 8);
	std::memcpy(bytes + 8, &high, 2);
}

long double RoundExtended80(long double value)
{
	unsigned char bytes[16];
	StoreExtended80(value, bytes);
	return LoadExtended80(bytes);
}

long double IntegerExtended80(uint64_t low, uint64_t high, bool negative)
{
	return ExtendedRounded(negative, (ExtendedWide(high) << 64) | low, 0);
}

long double CalculateExtended80(char operation, long double left, long double right)
{
	if (std::isnan(left) || std::isnan(right))
		return ExtendedNaN(left, right);
	if (operation == '-')
		right = -right;
	if (!std::isfinite(left) || !std::isfinite(right) || (operation == '/' && right == 0))
	{
		const long double result = operation == '*' ? left * right : operation == '/' ? left / right : left + right;
		if (std::isnan(result) && !std::isnan(left) && !std::isnan(right))
			return ExtendedBits(0xc000000000000000ull, 0xffff);
		return RoundExtended80(result);
	}
	unsigned char bytes[16];
	StoreExtended80(left, bytes);
	uint64_t a = 0, b = 0;
	uint16_t ae = 0, be = 0;
	std::memcpy(&a, bytes, 8);
	std::memcpy(&ae, bytes + 8, 2);
	StoreExtended80(right, bytes);
	std::memcpy(&b, bytes, 8);
	std::memcpy(&be, bytes + 8, 2);
	bool sign_a = (ae >> 15) != 0, sign_b = (be >> 15) != 0;
	int64_t exp_a = (ae & 0x7fff) ? (ae & 0x7fff) : 1;
	int64_t exp_b = (be & 0x7fff) ? (be & 0x7fff) : 1;
	exp_a -= 16383 + 63;
	exp_b -= 16383 + 63;
	if (operation == '*')
		return ExtendedRounded(sign_a != sign_b, ExtendedWide(a) * b, exp_a + exp_b);
	if (operation == '/')
	{
		if (a == 0)
			return ExtendedRounded(sign_a != sign_b, 0, 0);
		while ((a & kExtendedInteger) == 0)
		{
			a <<= 1;
			--exp_a;
		}
		while ((b & kExtendedInteger) == 0)
		{
			b <<= 1;
			--exp_b;
		}
		const ExtendedWide numerator = ExtendedWide(a) << 64;
		const ExtendedWide remainder = (numerator % b) << 2;
		ExtendedWide quotient = ((numerator / b) << 2) | (remainder / b);
		if (remainder % b != 0)
			quotient |= 1;
		return ExtendedRounded(sign_a != sign_b, quotient, exp_a - exp_b - 66);
	}
	if (exp_a < exp_b)
	{
		std::swap(a, b);
		std::swap(exp_a, exp_b);
		std::swap(sign_a, sign_b);
	}
	ExtendedWide x = ExtendedWide(a) << 3;
	const ExtendedWide y = ExtendedShiftJam(ExtendedWide(b) << 3, static_cast<unsigned>(exp_a - exp_b));
	if (sign_a == sign_b)
		x += y;
	else if (x >= y)
		x -= y;
	else
	{
		x = y - x;
		sign_a = sign_b;
	}
	if (x == 0)
		sign_a = sign_a && sign_b;
	return ExtendedRounded(sign_a, x, exp_a - 3);
}
#endif

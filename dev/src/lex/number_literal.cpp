#include "lex/number_literal.h"
#include "target_model.h"

#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "lex/interchange_float.h"
#include "lex/ud_suffix.h"
#include "preprocess/lexer/char_classes.h"

// The host's long double can differ from the target's extended format.
static_assert(sizeof(float) == 4 && sizeof(double) == 8, "IEEE single and double");
static_assert((LDBL_MANT_DIG == 53 && sizeof(long double) == 8) ||
		((LDBL_MANT_DIG == 64 || LDBL_MANT_DIG == 113) && sizeof(long double) == 16),
	"supported host long double representation");

namespace {

#if __LDBL_MANT_DIG__ == 64
// The x87 extended format occupies the first 10 of its 16 bytes.
const unsigned kLongDoubleValueBytes = 10;
#endif

// An integer-suffix ([lex.icon] 2.14.2): an optional unsigned-suffix and an
// optional long-suffix or long-long-suffix, in either order.
struct IntegerSuffix
{
	bool is_unsigned;
	unsigned longs;
};

bool TakeUnsignedSuffix(const char* text, uint32_t length, uint32_t& pos)
{
	if (pos < length && (text[pos] == 'u' || text[pos] == 'U'))
	{
		++pos;
		return true;
	}
	return false;
}

// CXC: the C++23 size suffix selects the target's size type, not the
// compiler host's. U may precede or follow Z, but L and Z cannot mix.
bool ParseSizeSuffix(const char* text, uint32_t length, bool& is_unsigned)
{
	uint32_t pos = 0;
	is_unsigned = TakeUnsignedSuffix(text, length, pos);
	if (pos == length || (text[pos] != 'z' && text[pos] != 'Z'))
		return false;
	++pos;
	if (!is_unsigned)
		is_unsigned = TakeUnsignedSuffix(text, length, pos);
	return pos == length;
}

unsigned TakeLongSuffix(const char* text, uint32_t length, uint32_t& pos)
{
	if (pos >= length || (text[pos] != 'l' && text[pos] != 'L'))
		return 0;
	// `ll` and `LL` are long-long-suffixes; `lL` and `Ll` are not.
	if (pos + 1 < length && text[pos + 1] == text[pos])
	{
		pos += 2;
		return 2;
	}
	++pos;
	return 1;
}

bool ParseIntegerSuffix(const char* text, uint32_t length, IntegerSuffix& suffix)
{
	uint32_t pos = 0;
	suffix.is_unsigned = TakeUnsignedSuffix(text, length, pos);
	suffix.longs = TakeLongSuffix(text, length, pos);
	if (!suffix.is_unsigned)
		suffix.is_unsigned = TakeUnsignedSuffix(text, length, pos);
	return pos == length;
}

bool IsImaginarySuffix(char ch)
{
	return ch == 'i' || ch == 'I' || ch == 'j' || ch == 'J';
}

bool ParseImaginaryIntegerSuffix(const char* text, uint32_t length, IntegerSuffix& suffix)
{
	char scalar[3];
	if (length == 0 || length > sizeof scalar + 1)
		return false;
	uint32_t marker = 0;
	while (marker < length && !IsImaginarySuffix(text[marker]))
		++marker;
	if (marker == length)
		return false;
	// The imaginary marker can separate U and L, but cannot split LL.
	if (marker != 0 && marker + 1 < length && (text[marker - 1] == 'l' || text[marker - 1] == 'L') &&
		(text[marker + 1] == 'l' || text[marker + 1] == 'L'))
		return false;
	std::memcpy(scalar, text, marker);
	std::memcpy(scalar + marker, text + marker + 1, length - marker - 1);
	return ParseIntegerSuffix(scalar, length - 1, suffix);
}

struct TypeList
{
	const FundamentalType* types;
	unsigned count;
};

template<unsigned N>
TypeList MakeTypeList(const FundamentalType (&types)[N])
{
	return TypeList{ types, N };
}

// [lex.icon] 2.14.2 Table 6: the candidate types of an integer literal, by
// suffix and by whether it is decimal.
TypeList CandidateTypes(const IntegerSuffix& suffix, bool decimal)
{
	typedef FundamentalType T;
	static const T kDecimal[] = { T::Int, T::LongInt, T::LongLongInt };
	static const T kOctalOrHex[] = { T::Int, T::UnsignedInt, T::LongInt, T::UnsignedLongInt, T::LongLongInt,
		T::UnsignedLongLongInt };
	static const T kUnsigned[] = { T::UnsignedInt, T::UnsignedLongInt, T::UnsignedLongLongInt };
	static const T kDecimalLong[] = { T::LongInt, T::LongLongInt };
	static const T kOctalOrHexLong[] = { T::LongInt, T::UnsignedLongInt, T::LongLongInt, T::UnsignedLongLongInt };
	static const T kUnsignedLong[] = { T::UnsignedLongInt, T::UnsignedLongLongInt };
	static const T kDecimalLongLong[] = { T::LongLongInt };
	static const T kOctalOrHexLongLong[] = { T::LongLongInt, T::UnsignedLongLongInt };
	static const T kUnsignedLongLong[] = { T::UnsignedLongLongInt };

	switch (suffix.longs)
	{
	case 0:
		if (suffix.is_unsigned)
			return MakeTypeList(kUnsigned);
		return decimal ? MakeTypeList(kDecimal) : MakeTypeList(kOctalOrHex);
	case 1:
		if (suffix.is_unsigned)
			return MakeTypeList(kUnsignedLong);
		return decimal ? MakeTypeList(kDecimalLong) : MakeTypeList(kOctalOrHexLong);
	default:
		if (suffix.is_unsigned)
			return MakeTypeList(kUnsignedLongLong);
		return decimal ? MakeTypeList(kDecimalLongLong) : MakeTypeList(kOctalOrHexLongLong);
	}
}

uint64_t MaxIntegerValue(FundamentalType type, target_model::Target target)
{
	switch (type)
	{
	case FundamentalType::Int:
		return 0x7FFFFFFFu;
	case FundamentalType::UnsignedInt:
		return 0xFFFFFFFFu;
	case FundamentalType::LongInt:
		return target_model::data_layout(target).long_bytes == 4 ? 0x7FFFFFFFu : 0x7FFFFFFFFFFFFFFFull;
	case FundamentalType::UnsignedLongInt:
		return target_model::data_layout(target).long_bytes == 4 ? 0xFFFFFFFFu : 0xFFFFFFFFFFFFFFFFull;
	case FundamentalType::LongLongInt:
		return 0x7FFFFFFFFFFFFFFFull;
	default:
		return 0xFFFFFFFFFFFFFFFFull;
	}
}

// The value of the digits [begin, end) in `radix`; false if it needs more
// than 64 bits.
bool AccumulateDigits(const char* text, uint32_t begin, uint32_t end, unsigned radix, uint64_t& value)
{
	value = 0;
	for (uint32_t i = begin; i < end; ++i)
	{
		if (text[i] == '\'')
			continue;
		const unsigned digit = static_cast<unsigned>(HexDigitValue(text[i]));
		if (value > (UINT64_MAX - digit) / radix)
			return false;
		value = value * radix + digit;
	}
	return true;
}

// Separators occur only between two digits of the same digit-sequence;
// exponent digits are decimal even in a hexadecimal floating literal.
uint32_t DigitsEnd(const char* text, uint32_t length, uint32_t begin, unsigned radix, NumberDialect dialect)
{
	uint32_t end = begin;
	for (; end < length; ++end)
	{
		if (IsHexDigit(text[end]) && static_cast<unsigned>(HexDigitValue(text[end])) < radix)
			continue;
		if (text[end] == '\'' && HasNumberSyntax(dialect, number_syntax::Separators) && end != begin &&
			end + 1 < length && IsHexDigit(text[end + 1]) &&
			static_cast<unsigned>(HexDigitValue(text[end + 1])) < radix)
			continue;
		break;
	}
	return end;
}

NumberLiteral SizeLiteral(uint64_t value, bool is_unsigned, bool decimal, target_model::Target target, uint32_t end)
{
	const bool narrow = target_model::is_i386(target);
	const FundamentalType signed_type = narrow ? FundamentalType::Int : FundamentalType::LongInt;
	const FundamentalType unsigned_type = narrow ? FundamentalType::UnsignedInt : FundamentalType::UnsignedLongInt;
	if (!is_unsigned && value <= MaxIntegerValue(signed_type, target))
		return NumberLiteral{ NumberLiteralKind::Integer, signed_type, false, end, value };
	if ((is_unsigned || !decimal) && value <= MaxIntegerValue(unsigned_type, target))
		return NumberLiteral{ NumberLiteralKind::Integer, unsigned_type, false, end, value };
	return NumberLiteral{ NumberLiteralKind::Invalid, FundamentalType::Int, false, end, 0 };
}

// An integer literal whose digits are [digits_begin, digits_end); anything
// after them must be an integer-suffix or a ud-suffix.
NumberLiteral ClassifyInteger(const char* text, uint32_t length, uint32_t digits_begin, uint32_t digits_end,
	unsigned radix, NumberDialect dialect, target_model::Target target)
{
	NumberLiteral result = { NumberLiteralKind::Invalid, FundamentalType::Int, false, length, 0 };
	bool is_unsigned = false;
	if (digits_end < length && HasNumberSyntax(dialect, number_syntax::SizeSuffix) &&
		ParseSizeSuffix(text + digits_end, length - digits_end, is_unsigned))
	{
		uint64_t value;
		if (!AccumulateDigits(text, digits_begin, digits_end, radix, value))
			return result;
		return SizeLiteral(value, is_unsigned, radix == 10, target, length);
	}
	IntegerSuffix suffix;
	NumberLiteralKind kind = NumberLiteralKind::Integer;
	if (!ParseIntegerSuffix(text + digits_end, length - digits_end, suffix))
		kind = HasNumberSyntax(dialect, number_syntax::Imaginary) &&
				ParseImaginaryIntegerSuffix(text + digits_end, length - digits_end, suffix)
			? NumberLiteralKind::ImaginaryInteger
			: NumberLiteralKind::Invalid;
	if (kind == NumberLiteralKind::Invalid)
	{
		// Phase 7 does not range-check a user-defined-integer-literal: the
		// literal operator selected later receives its characters or its
		// value (2.14.8p3), so any range check belongs to that call.
		if (IsUserDefinedSuffix(text + digits_end, length - digits_end,
				HasNumberSyntax(dialect, number_syntax::ReservedSuffix),
				HasNumberSyntax(dialect, number_syntax::SizeSuffix)))
		{
			result.kind = NumberLiteralKind::UserDefinedInteger;
			result.suffix_begin = digits_end;
		}
		return result;
	}

	uint64_t value;
	if (!AccumulateDigits(text, digits_begin, digits_end, radix, value))
		return result;
	const TypeList candidates = CandidateTypes(suffix, radix == 10);
	for (unsigned i = 0; i < candidates.count; ++i)
	{
		if (value <= MaxIntegerValue(candidates.types[i], target))
		{
			result.kind = kind;
			result.type = candidates.types[i];
			result.integer = value;
			return result;
		}
	}
	// No extended integer types: a value outside the list is ill-formed
	// (2.14.2p3).
	return result;
}

// Binary and C++29 explicit octal literals share non-decimal type selection.
NumberLiteral ClassifyPrefixed(
	const char* text, uint32_t length, NumberDialect dialect, target_model::Target target, unsigned radix)
{
	const uint32_t end = DigitsEnd(text, length, 2, radix, dialect);
	if (end == 2)
		return NumberLiteral{ NumberLiteralKind::Invalid, FundamentalType::Int, false, length, 0 };
	NumberLiteral result = ClassifyInteger(text, length, 2, end, radix, dialect, target);
	result.binary = radix == 2;
	return result;
}

NumberLiteral ClassifyFloating(const char* text, uint32_t length, uint32_t value_end, NumberDialect dialect);

NumberLiteral ClassifyHexadecimal(const char* text, uint32_t length, NumberDialect dialect, target_model::Target target)
{
	uint32_t end = DigitsEnd(text, length, 2, 16, dialect);
	const uint32_t integer_digits = end - 2;
	// A hexadecimal floating literal (C++17's 2.13.4, a GNU extension in
	// C++11): hex digits with an optional fraction, then a binary exponent,
	// which is required.
	uint32_t fraction_digits = 0;
	const bool point = end < length && text[end] == '.';
	if (point)
	{
		const uint32_t begin = ++end;
		end = DigitsEnd(text, length, begin, 16, dialect);
		fraction_digits = end - begin;
	}
	if (end < length && HasNumberSyntax(dialect, number_syntax::HexFloat) && (text[end] == 'p' || text[end] == 'P') &&
		integer_digits + fraction_digits != 0)
	{
		uint32_t exponent = end + 1;
		if (exponent < length && (text[exponent] == '+' || text[exponent] == '-'))
			++exponent;
		const uint32_t digits = exponent;
		exponent = DigitsEnd(text, length, exponent, 10, dialect);
		if (exponent != digits)
			return ClassifyFloating(text, length, exponent, dialect);
	}
	if (point || integer_digits == 0)
		return NumberLiteral{ NumberLiteralKind::Invalid, FundamentalType::Int, false, length, 0 };
	return ClassifyInteger(text, length, 2, end, 16, dialect, target);
}

// The end of an exponent-part starting at `pos`, or `pos` if there is none.
uint32_t ExponentEnd(const char* text, uint32_t length, uint32_t pos, NumberDialect dialect)
{
	if (pos >= length || (text[pos] != 'e' && text[pos] != 'E'))
		return pos;
	uint32_t end = pos + 1;
	if (end < length && (text[end] == '+' || text[end] == '-'))
		++end;
	if (end >= length || !IsAsciiDigit(text[end]))
		return pos;
	return DigitsEnd(text, length, end, 10, dialect);
}

// The extended floating type a suffix names (`f16`/`F16` ... `f64x`).
bool ExtendedFloatingSuffix(const char* suffix, uint32_t length, FundamentalType& type)
{
	if (length < 3 || length > 4 || (suffix[0] != 'f' && suffix[0] != 'F'))
		return false;
	static const struct
	{
		char spelling[4];
		FundamentalType type;
	} kSuffixes[] = { { "16", FundamentalType::Float16 }, { "32", FundamentalType::Float32 },
		{ "64", FundamentalType::Float64 }, { "128", FundamentalType::Float128 }, { "32x", FundamentalType::Float32x },
		{ "64x", FundamentalType::Float64x } };
	for (const auto& entry : kSuffixes)
	{
		if (entry.spelling[length - 1] == '\0' && std::memcmp(suffix + 1, entry.spelling, length - 1) == 0)
		{
			type = entry.type;
			return true;
		}
	}
	return false;
}

bool ParseFloatingSuffix(const char* suffix, uint32_t length, NumberDialect dialect, FundamentalType& type)
{
	if (length == 0)
		type = FundamentalType::Double;
	else if (length == 1 && (suffix[0] == 'f' || suffix[0] == 'F'))
		type = FundamentalType::Float;
	else if (length == 1 && (suffix[0] == 'l' || suffix[0] == 'L'))
		type = FundamentalType::LongDouble;
	else if (length == 1 && (suffix[0] == 'q' || suffix[0] == 'Q') &&
		HasNumberSyntax(dialect, number_syntax::QuadSuffix))
	{
		// GNU's `q` and `Q` name __float128 in both compilation and the
		// typed preprocessor stream; `l` and `L` name long double.
		type = FundamentalType::GnuFloat128;
	}
	else
		return HasNumberSyntax(dialect, number_syntax::ExtendedFloat) && ExtendedFloatingSuffix(suffix, length, type);
	return true;
}

// A floating literal whose value text ends at `value_end`.
NumberLiteral ClassifyFloating(const char* text, uint32_t length, uint32_t value_end, NumberDialect dialect)
{
	NumberLiteral result = { NumberLiteralKind::Invalid, FundamentalType::Double, false, value_end, 0 };
	const char* suffix = text + value_end;
	const uint32_t suffix_length = length - value_end;
	if (ParseFloatingSuffix(suffix, suffix_length, dialect, result.type))
		result.kind = NumberLiteralKind::Floating;
	else if (HasNumberSyntax(dialect, number_syntax::Imaginary) &&
		((IsImaginarySuffix(suffix[0]) && ParseFloatingSuffix(suffix + 1, suffix_length - 1, dialect, result.type)) ||
			(IsImaginarySuffix(suffix[suffix_length - 1]) &&
				ParseFloatingSuffix(suffix, suffix_length - 1, dialect, result.type))))
		result.kind = NumberLiteralKind::ImaginaryFloating;
	else if (IsUserDefinedSuffix(suffix, suffix_length, HasNumberSyntax(dialect, number_syntax::ReservedSuffix),
				 HasNumberSyntax(dialect, number_syntax::SizeSuffix)))
		result.kind = NumberLiteralKind::UserDefinedFloating;
	return result;
}

} // namespace

BitIntLiteral ClassifyBitInt(const char* text, uint32_t end, unsigned suffix_length, NumberDialect dialect)
{
	// C23 6.4.4.2: the smallest width representing the written magnitude,
	// with a sign bit for wb/WB. Small literals need only one word.
	if (end == 0)
		return BitIntLiteral{};
	unsigned radix = text[0] == '0' ? 8 : 10;
	uint32_t begin = 0;
	if (end >= 2 && text[0] == '0')
	{
		if (text[1] == 'x' || text[1] == 'X')
			radix = 16;
		else if (text[1] == 'b' || text[1] == 'B')
			radix = 2;
		if (radix != 8)
			begin = 2;
	}
	if (begin == end || DigitsEnd(text, end, begin, radix, dialect) != end)
		return BitIntLiteral{};
	uint64_t low = 0, high = 0;
	const uint64_t limit = UINT64_MAX / radix;
	const unsigned remainder = static_cast<unsigned>(UINT64_MAX % radix);
	for (uint32_t i = begin; i < end; ++i)
	{
		if (text[i] == '\'')
			continue;
		const unsigned digit = static_cast<unsigned>(HexDigitValue(text[i]));
		if (high == 0 && (low < limit || (low == limit && digit <= remainder)))
		{
			low = low * radix + digit;
			continue;
		}
		if (high > limit)
			return BitIntLiteral{};
		const unsigned __int128 carry = static_cast<unsigned __int128>(low) * radix + digit;
		const uint64_t upper = high * radix;
		const uint64_t extra = static_cast<uint64_t>(carry >> 64);
		if (extra > UINT64_MAX - upper)
			return BitIntLiteral{};
		high = upper + extra;
		low = static_cast<uint64_t>(carry);
	}
	const bool is_unsigned = suffix_length == 3;
	const unsigned value_bits = high != 0 ? 128 - __builtin_clzll(high) : low != 0 ? 64 - __builtin_clzll(low) : 1;
	const unsigned width = value_bits + !is_unsigned;
	if (width > target_model::bit_int_max_width)
		return BitIntLiteral{};
	return BitIntLiteral{ low, high, static_cast<uint8_t>(width), is_unsigned };
}

NumberLiteral ClassifyNumber(const char* text, uint32_t length, NumberDialect dialect, target_model::Target target)
{
	if (length >= 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
		return ClassifyHexadecimal(text, length, dialect, target);
	if (length >= 2 && text[0] == '0' && (text[1] == 'b' || text[1] == 'B') &&
		HasNumberSyntax(dialect, number_syntax::Binary))
		return ClassifyPrefixed(text, length, dialect, target, 2);
	if (length >= 2 && text[0] == '0' && (text[1] == 'o' || text[1] == 'O') &&
		HasNumberSyntax(dialect, number_syntax::ExplicitOctal))
		return ClassifyPrefixed(text, length, dialect, target, 8);

	uint32_t pos = DigitsEnd(text, length, 0, 10, dialect);
	const uint32_t integer_digits = pos;
	uint32_t fraction_digits = 0;
	bool floating = false;
	if (pos < length && text[pos] == '.')
	{
		floating = true;
		const uint32_t begin = ++pos;
		pos = DigitsEnd(text, length, begin, 10, dialect);
		fraction_digits = pos - begin;
	}
	if (integer_digits + fraction_digits == 0)
		return NumberLiteral{ NumberLiteralKind::Invalid, FundamentalType::Int, false, length, 0 };

	const uint32_t exponent_end = ExponentEnd(text, length, pos, dialect);
	if (floating || exponent_end != pos)
		return ClassifyFloating(text, length, exponent_end, dialect);

	// An integer: a leading 0 makes it octal, and `0` itself is octal.
	if (text[0] != '0')
		return ClassifyInteger(text, length, 0, integer_digits, 10, dialect, target);
	for (uint32_t i = 1; i < integer_digits; ++i)
	{
		if (text[i] != '\'' && !IsOctalDigit(text[i]))
			return NumberLiteral{ NumberLiteralKind::Invalid, FundamentalType::Int, false, length, 0 };
	}
	return ClassifyInteger(text, length, 0, integer_digits, 8, dialect, target);
}

bool UserIntegerValue(const char* spelling, uint32_t suffix_begin, uint64_t& value)
{
	if (suffix_begin >= 2 && spelling[0] == '0' && (spelling[1] == 'x' || spelling[1] == 'X'))
		return AccumulateDigits(spelling, 2, suffix_begin, 16, value);
	if (suffix_begin >= 2 && spelling[0] == '0' && (spelling[1] == 'b' || spelling[1] == 'B'))
		return AccumulateDigits(spelling, 2, suffix_begin, 2, value);
	if (suffix_begin >= 2 && spelling[0] == '0' && (spelling[1] == 'o' || spelling[1] == 'O'))
		return AccumulateDigits(spelling, 2, suffix_begin, 8, value);
	return AccumulateDigits(spelling, 0, suffix_begin, spelling[0] == '0' ? 8 : 10, value);
}

namespace {

bool ScanInterchangeLiteral(const std::string& text, const InterchangeFormat& format, uint64_t& low, uint64_t& high)
{
	if (ScanInterchangeValue(text.data(), text.size(), format, low, high))
		return true;
	const uint64_t exponent = 2 * format.max_exponent + 1;
	const unsigned fraction = format.precision - 1;
	low = 0;
	high = 0;
	if (format.precision == 64)
	{
		low = uint64_t(1) << 63;
		high = exponent;
	}
	else if (fraction < 64)
		low = exponent << fraction;
	else
		high = exponent << (fraction - 64);
	return false;
}

} // namespace

bool ScanFloatingValue(const char* text, uint32_t length, FundamentalType type, std::string& scratch,
	unsigned char* bytes, target_model::Target target)
{
	// The literal matches the floating-literal grammar, which strtof,
	// strtod and strtold accept in the "C" locale and round correctly. An
	// infinite result can only be an overflow.
	scratch.assign(text, length);
	if (std::memchr(text, '\'', length) != nullptr)
	{
		uint32_t out = 0;
		for (uint32_t i = 0; i < length; ++i)
			if (text[i] != '\'')
				scratch[out++] = text[i];
		scratch.resize(out);
	}
	switch (FloatingRepresentation(type, target))
	{
	case FundamentalType::Float16:
	case FundamentalType::BFloat16:
	case FundamentalType::Float128:
	case FundamentalType::GnuFloat128:
	{
		// Formats no host type has, rounded exactly.
		const FundamentalType representation = FloatingRepresentation(type, target);
		const bool half = representation == FundamentalType::Float16 || representation == FundamentalType::BFloat16;
		uint64_t low = 0, high = 0;
		const bool finite = ScanInterchangeLiteral(scratch,
			representation == FundamentalType::BFloat16 ? kBFloat16
				: half                                  ? kBinary16
														: kBinary128,
			low, high);
		std::memcpy(bytes, &low, half ? 2 : 8);
		if (!half)
			std::memcpy(bytes + 8, &high, 8);
		return finite;
	}
	case FundamentalType::Float:
	{
		const float value = std::strtof(scratch.c_str(), nullptr);
		std::memcpy(bytes, &value, sizeof value);
		return !std::isinf(value);
	}
	case FundamentalType::LongDouble:
	{
#if __LDBL_MANT_DIG__ != 64
		uint64_t low = 0, high = 0;
		const bool finite = ScanInterchangeLiteral(scratch, kExtended80, low, high);
		std::memset(bytes, 0, 16);
		std::memcpy(bytes, &low, 8);
		std::memcpy(bytes + 8, &high, 2);
		return finite;
#else
		const long double value = std::strtold(scratch.c_str(), nullptr);
		std::memset(bytes, 0, sizeof value);
		std::memcpy(bytes, &value, kLongDoubleValueBytes);
		return !std::isinf(value);
#endif
	}
	default:
	{
		const double value = std::strtod(scratch.c_str(), nullptr);
		std::memcpy(bytes, &value, sizeof value);
		return !std::isinf(value);
	}
	}
}

// SPDX-License-Identifier: Apache-2.0
#include "lowir/literals.h"
#include <cstdio>

static_assert(__LDBL_MANT_DIG__ == 64, "The comparison needs a Linux x86-64 x87 control");

#if !__STDC_HOSTED__
#include <cx/decimal_digits_core.hpp>
#endif

namespace {
using namespace lowir;

bool emit(std::FILE* file, const uint64_t* fields)
{
	const TypeKind kind = fields[0] == 32 ? TypeKind::F32 : fields[0] == 64 ? TypeKind::F64 : TypeKind::F80;
	const Literal bits = { fields[1], fields[2] };
	const bool finite = kind == TypeKind::F32 ? (bits.low & 0x7f800000) != 0x7f800000
		: kind == TypeKind::F64 ? (bits.low & 0x7ff0000000000000ull) != 0x7ff0000000000000ull
								: (bits.high & 0x7fff) != 0x7fff;
	std::string text = "=";
	append_float_literal(text, kind, bits, true, true);
	if (finite)
	{
		const bool negative = text[1] == '-';
		const unsigned start = negative ? 2 : 1;
		std::string scratch;
		TypeKind recovered_kind;
		Literal recovered{};
		if (!scan_float_literal(text.c_str() + start, text.size() - start, negative, TypeKind::Void, recovered_kind,
				recovered, scratch) || recovered_kind != kind || recovered.low != bits.low || recovered.high != bits.high)
			return false;
	}
	text.push_back('|');
	append_float_literal(text, kind, bits, false, false);
	text.push_back('\n');
	return std::fwrite(text.data(), 1, text.size(), file) == text.size();
}
}

int main()
{
#if !__STDC_HOSTED__
	// Largest x87 expansions. Both the smallest and the largest normal
	// exponent exercise the full 64-bit significand without trailing zeros.
	cx::detail::fp::x87_full small, large;
	cx::detail::fp::expand_x87(small, ~uint64_t(0), -16445);
	cx::detail::fp::expand_x87(large, ~uint64_t(1), 16320);
	if (small.count != 11514 || small.point != -4931 || large.count != 4933 || large.point != 4933)
		return 1;
#endif
	std::FILE* input = std::fopen("cases.bin", "rb");
	std::FILE* output = std::fopen("numbers.txt", "wb");
	if (!input || !output)
		return 2;
	uint64_t fields[3];
	while (std::fread(fields, sizeof fields, 1, input))
		if (!emit(output, fields))
			return 3;
	if (std::ferror(input) || std::fclose(input) || std::fclose(output))
		return 4;
	return 42;
}

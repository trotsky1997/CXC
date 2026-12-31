// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <string>

namespace lowir::detail {

// A hexadecimal integer followed, when present, by a binary fraction.
// The most significant fractional bit has weight 1/2. Preserve leading
// fractional zeros and omit trailing ones, as in a hexadecimal literal.
inline void append_float_hex(std::string& out, uint64_t whole, uint64_t fraction = 0)
{
	constexpr char digits[] = "0123456789abcdef";
	char reversed[16];
	unsigned count = 0;
	do
	{
		reversed[count++] = digits[whole & 15];
		whole >>= 4;
	} while (whole);
	out += "0x";
	while (count)
		out.push_back(reversed[--count]);
	if (fraction)
		out.push_back('.');
	while (fraction)
	{
		out.push_back(digits[fraction >> 60]);
		fraction <<= 4;
	}
}

} // namespace lowir::detail

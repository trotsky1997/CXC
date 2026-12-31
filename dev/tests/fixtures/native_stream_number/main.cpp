// SPDX-License-Identifier: Apache-2.0
#include <cstdint>
#include <cstdio>
#include <string>
#if __STDC_HOSTED__
#include <sstream>
#else
#include <cx/native_stream_number.hpp>
#endif

namespace {
bool format(std::string& text, double value, char style, int precision, unsigned flags)
{
#if __STDC_HOSTED__
	std::ostringstream stream;
	if (style == 'f') stream << std::fixed;
	if (style == 'e') stream << std::scientific;
	if (style == 'a') stream << std::hexfloat;
	if (flags & 1) stream << std::uppercase;
	if (flags & 2) stream << std::showpoint;
	if (flags & 4) stream << std::showpos;
	stream.precision(precision);
	stream << value;
	text = stream.str();
	return stream.good();
#else
	return cx::rt::stream_number(text, value, style, precision, flags & 1, flags & 2, flags & 4);
#endif
}
}

int main()
{
	std::string text = "unchanged";
#if !__STDC_HOSTED__
	if (format(text, 1.0, '?', 6, 0) || text != "unchanged")
		return 1;
#endif
	std::FILE* input = std::fopen("cases.bin", "rb");
	std::FILE* output = std::fopen("numbers.txt", "wb");
	if (!input || !output)
		return 2;
	uint64_t fields[3];
	while (std::fread(fields, sizeof fields, 1, input))
	{
		const double value = __builtin_bit_cast(double, fields[0]);
		const int precision = static_cast<int>(fields[1]);
		const char style = static_cast<char>(fields[2] & 255);
		const unsigned flags = static_cast<unsigned>(fields[2] >> 8);
		if (!format(text, value, style, precision, flags) || text.empty())
			return 3;
		if (std::fwrite(text.data(), 1, text.size(), output) != text.size() || std::fwrite("\n", 1, 1, output) != 1)
			return 4;
	}
	if (std::ferror(input) || std::fclose(input) || std::fclose(output))
		return 5;
	return 42;
}

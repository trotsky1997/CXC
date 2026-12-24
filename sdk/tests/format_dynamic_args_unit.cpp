// SPDX-License-Identifier: Apache-2.0
#if defined(CX_TEST_NATIVE_FORMAT)
#include <cx/format.hpp>
#else
#include <format>
#include <print>
#endif
#include <cstdlib>
#define CX_UNIT_REQUIRE(condition) do { if (!(condition)) std::abort(); } while (false)
#include <string_view>

int main()
{
	using namespace std::string_view_literals;
	int number = 42;
	bool flag = true;
	std::string text = "value";
	const char* literal = "text";
	char character = 'A';
	double real = 1.25;
	auto args = std::make_format_args(number, text, flag, literal, character, real);
	std::format_args view = args;
	CX_UNIT_REQUIRE(std::vformat("{} {} {} {} {} {:.2f}", view) == "42 value true text A 1.25");
	CX_UNIT_REQUIRE(std::vformat("{{{1}}} {0:#x} {1} {2:d}", view) == "{value} 0x2a value 1");
	CX_UNIT_REQUIRE(std::vformat("{{}}", std::format_args{}) == "{}");
	char output[64]{};
	auto end = std::vformat_to(output, "{1:>7}:{0:04x}", view);
	CX_UNIT_REQUIRE(std::string_view(output, size_t(end - output)) == "  value:002a"sv);

	// Stores borrow their arguments. Changes remain visible while they live.
	number = 15;
	text = "changed";
	flag = false;
	CX_UNIT_REQUIRE(std::vformat("{0} {1} {2}", view) == "15 changed false");
	CX_UNIT_REQUIRE(std::vformat("{}", std::make_format_args(number)) == "15");

	int width = 8;
	int precision = 2;
	std::string_view sv = "abcdef";
	auto dynamic = std::make_format_args(number, width, precision, real, sv);
	CX_UNIT_REQUIRE(std::vformat("{0:0{1}x}", dynamic) == "0000000f");
	CX_UNIT_REQUIRE(std::vformat("{3:.{2}f}", dynamic) == "1.25");
	CX_UNIT_REQUIRE(std::vformat("{4:>{1}.{2}}", dynamic) == "      ab");
	CX_UNIT_REQUIRE(std::vformat("{0:{1}}", dynamic) == "      15");
	const std::locale selected;
	CX_UNIT_REQUIRE(std::vformat(selected, "{0:04x}", view) == "000f");
	end = std::vformat_to(output, selected, "{2}:{0}", view);
	CX_UNIT_REQUIRE(std::string_view(output, size_t(end - output)) == "false:15"sv);

#if defined(__cpp_exceptions)
	auto rejects = [&](std::string_view fmt, std::format_args values) {
		bool caught = false;
		try { (void)std::vformat(fmt, values); }
		catch (const std::format_error& error) { caught = error.what()[0] != '\0'; }
		CX_UNIT_REQUIRE(caught);
	};
	rejects("{", view);
	rejects("}", view);
	rejects("{} {0}", view);
	rejects("{0} {}", view);
	rejects("{6}", view);
	rejects("{00}", view);
	rejects("{0:s}", view);
	rejects("{1:d}", view);
	rejects("{0:{2}}", view);
	rejects("{0:.2}", view);
	rejects("{0:{1}", dynamic);
	width = -1;
	rejects("{0:{1}}", dynamic);
	width = 8;
	precision = -1;
	rejects("{3:.{2}f}", dynamic);
	unsigned long long huge = ~0ull;
	auto oversized = std::make_format_args(huge);
	rejects("{0:{0}}", oversized);
	const char* null_text = nullptr;
	auto null_args = std::make_format_args(null_text);
	rejects("{}", null_args);
	bool caught = false;
	try { (void)std::vformat_to(output, "{99}", view); }
	catch (const std::format_error&) { caught = true; }
	CX_UNIT_REQUIRE(caught);
#endif
}

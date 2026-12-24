// SPDX-License-Identifier: Apache-2.0
#include <format>
#include <print>
#include <cassert>
#include <string_view>

int main() {
	using namespace std::string_view_literals;
	assert(std::format("hello {}", "cx") == "hello cx");
	assert(std::format("{1} then {0}", 7, "value") == "value then 7");
	assert(std::format("{{{}}}", 42) == "{42}");
	assert(std::format("{:>5}", "x") == "    x");
	assert(std::format("{:.3}", "format") == "for");
	assert(std::format("{:#x}", 255) == "0xff");
	assert(std::format("{:08d}", 23) == "00000023");
	assert(std::format("{:.2f}", 1.25) == "1.25");
	assert(std::format("{:.2e}", 12.5) == "1.25e+01");
	assert(std::formatted_size("{}:{}", 12, "ab") == 5);
	assert(std::format("{0:0{1}x}", 42, 4) == "002a");
	assert(std::format("{:.{}f}", 1.25, 2) == "1.25");
	assert(std::format("{:^5}", "x") == "  x  ");
	std::string_view dynamic = "{1}:{0:#x}";
	assert(std::format(std::runtime_format(dynamic), 42, "value") == "value:0x2a");
	char output[8]{};
	std::format_to(output, "{}", "done");
	assert(std::string_view(output, 4) == "done"sv);
	char limited[5] = {'?', '?', '?', '?', '!'};
	auto cut = std::format_to_n(limited, 4, "{}-{}", "abcd", 7);
	assert(cut.out == limited + 4 && cut.size == 6);
	assert(std::string_view(limited, 4) == "abcd" && limited[4] == '!');
	auto empty = std::format_to_n(limited, 0, "{}", "content");
	assert(empty.out == limited && empty.size == 7 && limited[0] == 'a');
#if defined(__cpp_exceptions)
	bool caught = false;
	try { (void)std::format(std::runtime_format("{"), 1); }
	catch (const std::format_error& error) { caught = error.what()[0] != '\0'; }
	assert(caught);
	caught = false;
	try { (void)std::format(std::runtime_format("{} {0}"), 1); }
	catch (const std::format_error&) { caught = true; }
	assert(caught);
	caught = false;
	try { (void)std::format(std::runtime_format("{:>{}}"), "x", -1); }
	catch (const std::format_error&) { caught = true; }
	assert(caught);
#endif
}

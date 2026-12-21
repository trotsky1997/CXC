// SPDX-License-Identifier: Apache-2.0
#include <memory>
#include <string>
#include <format>
#include <vector>
#include <print>
int main()
{
	std::vector<int> v{ 1, 2, 3 };
	auto n = std::make_unique<int>(42);
	auto tag = std::format("{:#x}", *n);
	std::string s = "cx";
	std::println("Hello, {}! {} {}", s, tag, v.front() + v.back());
	return 0;
}

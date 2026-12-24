// SPDX-License-Identifier: Apache-2.0
#include <source_location>

#ifndef __cpp_lib_source_location
#error "source_location feature macro is missing"
#endif

static_assert(__cpp_lib_source_location >= 201907L);

namespace
{
constexpr bool equal(const char* a, const char* b) noexcept
{
	while (*a && *a == *b)
	{
		++a;
		++b;
	}
	return *a == *b;
}

constexpr bool contains(const char* text, const char* part) noexcept
{
	for (; *text; ++text)
	{
		const char* a = text;
		const char* b = part;
		while (*b && *a == *b)
		{
			++a;
			++b;
		}
		if (!*b)
			return true;
	}
	return !*part;
}

constexpr std::source_location capture_caller(
	std::source_location location = std::source_location::current()) noexcept
{
	return location;
}

constexpr bool check_direct() noexcept
{
	constexpr unsigned expected_line = __LINE__ + 1;
	constexpr auto location = std::source_location::current();
	return location.line() == expected_line
	    && equal(location.file_name(), __FILE__)
	    && contains(location.function_name(), "check_direct");
}

constexpr bool check_default_argument() noexcept
{
	constexpr unsigned expected_line = __LINE__ + 1;
	constexpr auto location = capture_caller();
	return location.line() == expected_line
	    && equal(location.file_name(), __FILE__)
	    && contains(location.function_name(), "check_default_argument");
}

constexpr bool check_copy() noexcept
{
	constexpr auto original = std::source_location::current();
	constexpr auto copy = original;
	return copy.line() == original.line()
	    && copy.column() == original.column()
	    && equal(copy.file_name(), original.file_name())
	    && equal(copy.function_name(), original.function_name());
}

constexpr bool check_default_construction() noexcept
{
	constexpr std::source_location location;
	return location.line() == 0 && location.column() == 0
	    && equal(location.file_name(), "")
	    && equal(location.function_name(), "");
}

static_assert(check_direct());
static_assert(check_default_argument());
static_assert(check_copy());
#if !__STDC_HOSTED__
static_assert(check_default_construction());
#endif

static_assert(noexcept(std::source_location::current()));
static_assert(noexcept(std::source_location{}.line()));
static_assert(noexcept(std::source_location{}.column()));
static_assert(noexcept(std::source_location{}.file_name()));
static_assert(noexcept(std::source_location{}.function_name()));

bool check_runtime() noexcept
{
	const unsigned expected_line = __LINE__ + 1;
	const auto location = capture_caller();
	return location.line() == expected_line
	    && equal(location.file_name(), __FILE__)
	    && contains(location.function_name(), "check_runtime");
}
}

int main()
{
	return check_direct() && check_default_argument() && check_copy()
	    && check_runtime() ? 0 : 1;
}

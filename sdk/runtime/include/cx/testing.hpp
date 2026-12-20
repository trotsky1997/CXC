// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdio>
#include <exception>
#include <functional>
#include <source_location>
#include <string_view>
#include <utility>

namespace cx::testing::impl
{
class suite
{
	std::size_t checks_ = 0;
	std::size_t failures_ = 0;
	std::string_view test_ = "unnamed";

	static void text(std::string_view s)
	{
		if (!s.empty())
			std::fwrite(s.data(), 1, s.size(), stderr);
	}

public:
	std::size_t checks() const noexcept { return checks_; }
	std::size_t failures() const noexcept { return failures_; }
	int result() const noexcept { return failures_ ? 1 : 0; }

	bool expect(bool ok, std::string_view message = "expectation failed",
	            std::source_location at = std::source_location::current())
	{
		++checks_;
		if (!ok)
		{
			++failures_;
			std::fprintf(stderr, "%s:%u: ", at.file_name(), unsigned(at.line()));
			text(test_);
			text(": ");
			text(message);
			text("\n");
		}
		return ok;
	}

	template<class A, class B>
	bool equal(const A& actual, const B& expected, std::string_view message = "values differ",
	           std::source_location at = std::source_location::current())
	{
		return expect(actual == expected, message, at);
	}

	template<class F>
	bool test(std::string_view name, F&& body, std::source_location at = std::source_location::current())
	{
		auto before = failures_;
		auto previous = test_;
		test_ = name;
		try
		{
			std::invoke(std::forward<F>(body), *this);
		}
		catch (const std::exception& e)
		{
			expect(false, e.what(), at);
		}
		catch (...)
		{
			expect(false, "unhandled exception", at);
		}
		test_ = previous;
		return before == failures_;
	}
};
}

#ifndef CX_DETAIL_BUILD_MODULE
namespace cx::testing
{
	using impl::suite;
}
#endif

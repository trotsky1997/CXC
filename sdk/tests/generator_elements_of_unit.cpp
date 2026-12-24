// SPDX-License-Identifier: Apache-2.0
#if defined(CX_TEST_NATIVE_GENERATOR)
#include <cx/generator.hpp>
#else
#include <generator>
#endif

#if defined(__cpp_impl_coroutine) && __cpp_impl_coroutine >= 201902L
#include <cstdlib>
#define CX_UNIT_REQUIRE(condition) do { if (!(condition)) std::abort(); } while (false)
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
#include <stdexcept>
#endif

namespace {
std::generator<int> numbers(int first, int last)
{
	for (int i = first; i < last; ++i)
		co_yield i;
}

std::generator<int> composed(std::vector<int>& borrowed, int& progress)
{
	++progress;
	co_yield 1;
	co_yield std::ranges::elements_of(borrowed);
	std::vector<int> owned{4, 5};
	co_yield std::ranges::elements_of(std::move(owned));
	co_yield std::ranges::elements_of(numbers(0, 0));
	co_yield std::ranges::elements_of(numbers(6, 8));
	++progress;
	co_yield 8;
}

std::generator<int> recursive(int depth)
{
	if (depth == 0)
		co_yield 0;
	else
	{
		co_yield std::ranges::elements_of(recursive(depth - 1));
		co_yield depth;
	}
}

std::generator<int&> aliases(int (&values)[3])
{
	co_yield std::ranges::elements_of(values);
}

std::generator<const int&> const_aliases(int (&values)[3])
{
	co_yield std::ranges::elements_of(aliases(values));
}

std::generator<double> converted()
{
	co_yield std::ranges::elements_of(numbers(1, 4));
}

std::generator<std::unique_ptr<int>> owned_values()
{
	std::vector<std::unique_ptr<int>> values;
	values.push_back(std::make_unique<int>(17));
	co_yield std::ranges::elements_of(values | std::views::as_rvalue);
}

struct guard
{
	int& live;
	explicit guard(int& n) : live(n) { ++live; }
	~guard() { --live; }
};

std::generator<int> tracked_child(int& live)
{
	guard g(live);
	co_yield 10;
	co_yield 20;
}

std::generator<int> tracked_parent(int& live)
{
	guard g(live);
	co_yield std::ranges::elements_of(tracked_child(live));
	co_yield 30;
}

#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
std::generator<int> failing_child(bool early, int& live)
{
	guard g(live);
	if (early)
		throw std::runtime_error("early");
	co_yield 1;
	throw std::runtime_error("late");
}

std::generator<int> recovering(bool early, int& live, bool recover)
{
	guard g(live);
	if (recover)
	{
		try
		{
			co_yield std::ranges::elements_of(failing_child(early, live));
		}
		catch (const std::runtime_error&)
		{
			live += 0;
		}
		co_yield 2;
	}
	else
		co_yield std::ranges::elements_of(failing_child(early, live));
}
#endif

static_assert(std::ranges::input_range<std::generator<int>>);
static_assert(!std::ranges::forward_range<std::generator<int>>);
}

int main()
{
	{
		std::vector<int> borrowed{2, 3};
		int progress = 0;
		auto values = composed(borrowed, progress);
		CX_UNIT_REQUIRE(progress == 0);
		auto it = values.begin();
		CX_UNIT_REQUIRE(progress == 1 && *it == 1);
		borrowed[0] = 22;
		const int expected[] = {22, 3, 4, 5, 6, 7, 8};
		for (int value : expected)
		{
			++it;
			CX_UNIT_REQUIRE(it != values.end() && *it == value);
		}
		++it;
		CX_UNIT_REQUIRE(it == values.end() && progress == 2);
	}
	{
		int count = 0;
		for (int value : recursive(256))
			CX_UNIT_REQUIRE(value == count++);
		CX_UNIT_REQUIRE(count == 257);
	}
	{
		int values[] = {1, 2, 3};
		int i = 0;
		for (const int& value : const_aliases(values))
		{
			CX_UNIT_REQUIRE(std::addressof(value) == std::addressof(values[i]));
			++i;
		}
		CX_UNIT_REQUIRE(i == 3);
		for (int& value : aliases(values))
			value *= 2;
		CX_UNIT_REQUIRE(values[0] == 2 && values[1] == 4 && values[2] == 6);
	}
	{
		double expected = 1;
		for (double value : converted())
			CX_UNIT_REQUIRE(value == expected++);
		CX_UNIT_REQUIRE(expected == 4);
		auto values = owned_values();
		auto it = values.begin();
		std::unique_ptr<int> value = *it;
		CX_UNIT_REQUIRE(value && *value == 17);
		++it;
		CX_UNIT_REQUIRE(it == values.end());
	}
	{
		int live = 0;
		{
			auto values = tracked_parent(live);
			CX_UNIT_REQUIRE(live == 0);
			auto it = values.begin();
			CX_UNIT_REQUIRE(live == 2 && *it == 10);
			auto owner = std::move(values);
			CX_UNIT_REQUIRE(values.begin() == values.end());
			++it;
			CX_UNIT_REQUIRE(*it == 20 && live == 2);
		}
		CX_UNIT_REQUIRE(live == 0);
		{
			auto values = tracked_parent(live);
			auto it = values.begin();
			++it;
			++it;
			CX_UNIT_REQUIRE(*it == 30 && live == 1);
			++it;
			CX_UNIT_REQUIRE(it == values.end() && live == 0);
		}
	}
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
	for (bool early : {false, true})
	{
		for (bool recover : {false, true})
		{
			int live = 0;
			bool caught = false;
			int count = 0;
			{
				auto values = recovering(early, live, recover);
				try
				{
					for (int value : values)
					{
						if (count == 0 && !early)
							CX_UNIT_REQUIRE(value == 1);
						else
							CX_UNIT_REQUIRE(recover && value == 2);
						++count;
					}
				}
				catch (const std::runtime_error&)
				{
					caught = true;
				}
			}
			CX_UNIT_REQUIRE(caught == !recover);
			CX_UNIT_REQUIRE(count == (early ? 0 : 1) + (recover ? 1 : 0));
			CX_UNIT_REQUIRE(live == 0);
		}
	}
#endif
	return 0;
}
#else
int main() { return 0; }
#endif

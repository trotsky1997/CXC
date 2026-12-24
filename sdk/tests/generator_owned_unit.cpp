// SPDX-License-Identifier: Apache-2.0
#include <generator>

#if defined(__cpp_impl_coroutine) && __cpp_impl_coroutine >= 201902L
#include <cassert>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
#include <stdexcept>
#endif

namespace {
std::generator<int> sequence(int count)
{
	for (int i = 0; i < count; ++i)
		co_yield i;
}

std::generator<int&> references(int (&values)[3])
{
	for (int& value : values)
		co_yield value;
}

std::generator<const int&> const_references(const int (&values)[3])
{
	for (const int& value : values)
		co_yield value;
}

std::generator<int> copied_lvalue()
{
	int value = 42;
	co_yield value;
	assert(value == 42);
}

std::generator<std::unique_ptr<int>> move_values()
{
	co_yield std::make_unique<int>(17);
}

struct lifetime_guard
{
	int& live;
	explicit lifetime_guard(int& count) : live(count) { ++live; }
	~lifetime_guard() { --live; }
};

std::generator<int> tracked(int& live)
{
	lifetime_guard guard(live);
	co_yield 1;
	co_yield 2;
}

#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
std::generator<int> failing(bool before_first, int& live)
{
	lifetime_guard guard(live);
	if (before_first)
		throw std::runtime_error("initial failure");
	co_yield 7;
	throw std::runtime_error("resumption failure");
}
#endif

static_assert(!std::is_copy_constructible_v<std::generator<int>>);
static_assert(!std::is_copy_assignable_v<std::generator<int>>);
static_assert(std::is_nothrow_move_constructible_v<std::generator<int>>);
static_assert(std::is_nothrow_move_assignable_v<std::generator<int>>);
static_assert(std::ranges::input_range<std::generator<int>>);
static_assert(!std::ranges::forward_range<std::generator<int>>);
static_assert(std::is_same_v<std::ranges::range_reference_t<std::generator<int&>>, int&>);
}

int main()
{
	{
		auto values = sequence(4);
		int expected = 0;
		for (int value : values)
			assert(value == expected++);
		assert(expected == 4);
		auto empty = sequence(0);
		assert(empty.begin() == empty.end());
	}
	{
		int values[] = {1, 2, 3};
		for (int& value : references(values))
			value *= 2;
		assert(values[0] == 2 && values[1] == 4 && values[2] == 6);
		int index = 0;
		for (const int& value : const_references(values))
			assert(std::addressof(value) == std::addressof(values[index++]));
		assert(index == 3);
	}
	{
		int count = 0;
		for (int value : copied_lvalue())
		{
			assert(value == 42);
			++count;
		}
		assert(count == 1);
		auto values = move_values();
		auto it = values.begin();
		std::unique_ptr<int> value = *it;
		assert(value && *value == 17);
		++it;
		assert(it == values.end());
	}
	{
		int live = 0;
		{
			auto original = tracked(live);
			assert(live == 0);
			auto it = original.begin();
			assert(live == 1 && *it == 1);
			auto owner = std::move(original);
			assert(original.begin() == original.end());
			assert(*it == 1);
			++it;
			assert(*it == 2);
		}
		assert(live == 0);
		{
			auto first = tracked(live);
			auto second = tracked(live);
			auto it = first.begin();
			assert(*it == 1);
			assert(live == 1);
			first = std::move(second);
			assert(live == 0);
			auto next = first.begin();
			assert(*next == 1 && live == 1);
		}
		assert(live == 0);
	}
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
	for (bool before_first : {false, true})
	{
		int live = 0;
		bool caught = false;
		{
			auto values = failing(before_first, live);
			try
			{
				auto it = values.begin();
				assert(!before_first && *it == 7);
				++it;
			}
			catch (const std::runtime_error&)
			{
				caught = true;
			}
		}
		assert(caught && live == 0);
	}
#endif
	return 0;
}
#else
int main() { return 0; }
#endif

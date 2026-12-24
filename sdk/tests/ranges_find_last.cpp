// SPDX-License-Identifier: Apache-2.0
#include <cx/ranges_find_last.hpp>

#include <array>
#include <concepts>
#include <iterator>
#include <ranges>
#include <utility>

namespace {

struct forward_it {
    using value_type = int;
    using difference_type = std::ptrdiff_t;
    using iterator_concept = std::forward_iterator_tag;
    using iterator_category = std::forward_iterator_tag;

    const int* p = nullptr;
    constexpr const int& operator*() const { return *p; }
    constexpr forward_it& operator++() { ++p; return *this; }
    constexpr forward_it operator++(int) { auto old = *this; ++*this; return old; }
    friend constexpr bool operator==(forward_it, forward_it) = default;
};

struct sentinel {
    const int* p = nullptr;
    friend constexpr bool operator==(forward_it it, sentinel end) { return it.p == end.p; }
};

struct forward_range {
    const int* first;
    const int* last;
    constexpr forward_it begin() const { return {first}; }
    constexpr sentinel end() const { return {last}; }
};

static_assert(std::ranges::forward_range<forward_range>);
static_assert(!std::ranges::bidirectional_range<forward_range>);
static_assert(!std::ranges::common_range<forward_range>);

struct item { int key; };

constexpr bool predicate_cases()
{
    const int values[] = {1, 2, 3, 4, 5};
    forward_range range{values, values + 5};
    auto even = [](int x) { return x % 2 == 0; };
    auto a = cx::ranges::find_last_if(range, even);
    auto b = cx::ranges::find_last_if_not(range.begin(), range.end(), even);
    auto c = cx::ranges::find_last(range.begin(), range.end(), 2);
    return a.begin().p == values + 3 && a.end().p == values + 5 &&
           b.begin().p == values + 4 && b.end().p == values + 5 &&
           c.begin().p == values + 1 && c.end().p == values + 5;
}

constexpr bool projection_cases()
{
    const item values[] = {{2}, {1}, {2}, {3}};
    auto a = cx::ranges::find_last(values, 2, &item::key);
    auto b = cx::ranges::find_last_if(values, [](int x) { return x == 2; }, &item::key);
    auto c = cx::ranges::find_last_if_not(values, [](int x) { return x == 2; }, &item::key);
    return a.begin() == values + 2 && a.end() == values + 4 &&
           b.begin() == values + 2 && c.begin() == values + 3;
}

constexpr bool empty_and_missing_cases()
{
    const int values[] = {1, 2, 3};
    forward_range range{values, values + 3};
    forward_range empty{values, values};
    auto a = cx::ranges::find_last(range, 9);
    auto b = cx::ranges::find_last_if(range, [](int) { return false; });
    auto c = cx::ranges::find_last_if_not(range, [](int) { return true; });
    auto d = cx::ranges::find_last(empty, 1);
    return a.empty() && a.begin().p == values + 3 &&
           b.empty() && b.begin().p == values + 3 &&
           c.empty() && c.begin().p == values + 3 &&
           d.empty() && d.begin().p == values;
}

constexpr bool temporary_cases()
{
    int values[] = {1, 2, 1};
    auto borrowed = cx::ranges::find_last(std::span<int>(values), 1);
    return std::to_address(borrowed.begin()) == values + 2 && std::to_address(borrowed.end()) == values + 3;
}

using array_type = std::array<int, 3>;
static_assert(std::same_as<decltype(cx::ranges::find_last(std::declval<array_type>(), 1)),
                           std::ranges::dangling>);
static_assert(std::same_as<decltype(cx::ranges::find_last_if(std::declval<array_type>(),
                               [](int) { return true; })), std::ranges::dangling>);
static_assert(std::same_as<decltype(cx::ranges::find_last_if_not(std::declval<array_type>(),
                               [](int) { return true; })), std::ranges::dangling>);
static_assert(predicate_cases());
static_assert(projection_cases());
static_assert(empty_and_missing_cases());
static_assert(temporary_cases());

}

int main() { return 0; }

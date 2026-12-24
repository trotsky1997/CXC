// SPDX-License-Identifier: Apache-2.0
#include <cx/ranges_contains_subrange.hpp>

#include <array>
#include <forward_list>
#include <iterator>
#include <ranges>
#include <span>

namespace {

constexpr bool subsequences()
{
    constexpr std::array haystack{1, 2, 1, 2, 1, 3};
    constexpr std::array overlap{1, 2, 1, 3};
    constexpr std::array absent{1, 2, 3};
    constexpr std::array<int, 0> empty{};
    return cx::ranges::contains_subrange(haystack, empty) &&
           cx::ranges::contains_subrange(empty, empty) &&
           !cx::ranges::contains_subrange(empty, overlap) &&
           cx::ranges::contains_subrange(haystack, overlap) &&
           !cx::ranges::contains_subrange(haystack, absent) &&
           cx::ranges::contains_subrange(haystack.begin(), haystack.end(), overlap.begin(), overlap.end());
}
static_assert(subsequences());

struct item { int key; };
struct pattern { int value; };

constexpr bool projections()
{
    constexpr std::array haystack{item{1}, item{2}, item{3}};
    constexpr std::array needle{pattern{12}, pattern{13}};
    auto equivalent = [](int a, int b) { return a + 10 == b; };
    return cx::ranges::contains_subrange(haystack, needle, equivalent, &item::key, &pattern::value) &&
           cx::ranges::contains(haystack, 2, &item::key) &&
           !cx::ranges::contains(haystack, 4, &item::key);
}
static_assert(projections());

// Copies share a cursor, so advancing any copy consumes the same input.
struct single_pass {
    using value_type = int;
    using difference_type = std::ptrdiff_t;
    using iterator_concept = std::input_iterator_tag;
    const int** cursor = nullptr;

    constexpr const int& operator*() const { return **cursor; }
    constexpr single_pass& operator++() { ++*cursor; return *this; }
    constexpr void operator++(int) { ++*this; }
};

struct input_end {
    const int* end = nullptr;
    friend constexpr bool operator==(single_pass it, input_end sentinel)
    {
        return *it.cursor == sentinel.end;
    }
};

static_assert(std::input_iterator<single_pass>);
static_assert(!std::forward_iterator<single_pass>);
static_assert(std::sentinel_for<input_end, single_pass>);

constexpr bool single_pass_contains()
{
    constexpr int values[]{4, 7, 9};
    const int* cursor = values;
    auto range = std::ranges::subrange(single_pass{&cursor}, input_end{values + 3});
    if (!cx::ranges::contains(range, 7) || cursor != values + 1)
        return false;
    return !cx::ranges::contains(single_pass{&cursor}, input_end{values + 3}, 5) && cursor == values + 3;
}
static_assert(single_pass_contains());

// Exercise forward-only, non-contiguous storage in the test entry point.
bool forward_contains()
{
    const std::forward_list<int> haystack{1, 2, 1, 2, 3};
    const std::forward_list<int> needle{1, 2, 3};
    return cx::ranges::contains_subrange(haystack, needle);
}

}

int main()
{
    return forward_contains() ? 0 : 1;
}

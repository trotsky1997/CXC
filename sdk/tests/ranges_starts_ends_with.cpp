// SPDX-License-Identifier: Apache-2.0
#include <cx/ranges_starts_ends_with.hpp>

#include <cassert>
#include <concepts>
#include <functional>
#include <iterator>
#include <ranges>
#include <utility>

namespace {

struct item {
    int value;
};

struct input_iter {
    using value_type = int;
    using difference_type = std::ptrdiff_t;
    using iterator_concept = std::input_iterator_tag;

    const int* ptr = nullptr;

    constexpr input_iter() = default;
    constexpr explicit input_iter(const int* p) : ptr(p) {}
    input_iter(const input_iter&) = delete;
    input_iter& operator=(const input_iter&) = delete;
    constexpr input_iter(input_iter&&) = default;
    constexpr input_iter& operator=(input_iter&&) = default;
    constexpr const int& operator*() const { return *ptr; }
    constexpr input_iter& operator++() { ++ptr; return *this; }
    constexpr void operator++(int) { ++ptr; }
};

struct sized_end {
    const int* ptr = nullptr;
    friend constexpr bool operator==(const input_iter& i, sized_end s) { return i.ptr == s.ptr; }
    friend constexpr std::ptrdiff_t operator-(sized_end s, const input_iter& i) { return s.ptr - i.ptr; }
    friend constexpr std::ptrdiff_t operator-(const input_iter& i, sized_end s) { return i.ptr - s.ptr; }
};

struct unsized_end {
    const int* ptr = nullptr;
    friend constexpr bool operator==(const int* i, unsized_end s) { return i == s.ptr; }
};

struct sized_input_range {
    const int* first;
    const int* last;
    constexpr input_iter begin() const { return input_iter(first); }
    constexpr struct unsized_sized_range_end_dummy end_unused() const = delete;
};

struct input_range_with_size {
    const int* first;
    const int* last;
    constexpr input_iter begin() const { return input_iter(first); }
    struct sentinel {
        const int* ptr;
        friend constexpr bool operator==(const input_iter& i, sentinel s) { return i.ptr == s.ptr; }
    };
    constexpr sentinel end() const { return {last}; }
    constexpr auto size() const { return static_cast<std::size_t>(last - first); }
};

static_assert(std::input_iterator<input_iter>);
static_assert(!std::forward_iterator<input_iter>);
static_assert(std::sized_sentinel_for<sized_end, input_iter>);
static_assert(std::ranges::sized_range<input_range_with_size>);
static_assert(!std::sized_sentinel_for<input_range_with_size::sentinel, input_iter>);
static_assert(std::sentinel_for<unsized_end, const int*>);

constexpr bool test_sequences()
{
    constexpr int values[] = {1, 2, 3, 4};
    constexpr int prefix[] = {1, 2};
    constexpr int suffix[] = {3, 4};
    constexpr int absent[] = {8, 9};
    auto empty = std::ranges::subrange(values, values);

    if (!cx::ranges::starts_with(empty, empty) || !cx::ranges::ends_with(empty, empty))
        return false;
    if (!cx::starts_with(values, empty) || !cx::ends_with(values, empty))
        return false;
    if (cx::starts_with(empty, values) || cx::ends_with(empty, values))
        return false;
    if (!cx::starts_with(values, prefix) || !cx::ends_with(values, suffix))
        return false;
    if (!cx::starts_with(values, values) || !cx::ends_with(values, values))
        return false;
    if (cx::starts_with(values, absent) || cx::ends_with(values, absent) ||
        cx::starts_with(values, suffix) || cx::ends_with(values, prefix))
        return false;
    if (cx::starts_with(prefix, values) || cx::ends_with(suffix, values))
        return false;

    auto noncommon = std::ranges::subrange(values + 0, unsized_end{values + 4});
    auto tail = std::ranges::subrange(values + 2, unsized_end{values + 4});
    return cx::ends_with(noncommon, tail) &&
           cx::ends_with(values + 0, unsized_end{values + 4}, values + 2, unsized_end{values + 4});
}

constexpr bool test_input()
{
    constexpr int values[] = {1, 2, 3, 4};
    if (!cx::starts_with(input_iter(values), sized_end{values + 4},
                         input_iter(values), sized_end{values + 2}))
        return false;
    if (!cx::ends_with(input_iter(values), sized_end{values + 4},
                       input_iter(values + 2), sized_end{values + 4}))
        return false;
    if (cx::ends_with(input_iter(values), sized_end{values + 2},
                      input_iter(values), sized_end{values + 4}))
        return false;
    input_range_with_size full{values, values + 4};
    input_range_with_size tail{values + 2, values + 4};
    return cx::ends_with(full, tail) && !cx::ends_with(tail, full) &&
           cx::starts_with(full, full);
}

constexpr bool test_projections()
{
    constexpr item values[] = {{1}, {2}, {3}};
    constexpr item prefix[] = {{1}, {2}};
    constexpr int suffix[] = {3};
    constexpr auto equal = std::ranges::equal_to{};
    if (!cx::starts_with(values, prefix, equal, &item::value, &item::value))
        return false;
    if (!cx::ends_with(values, suffix, equal, &item::value))
        return false;
    if (!cx::ends_with(values + 0, values + 3, prefix + 1, prefix + 2,
                       std::greater<>{}, &item::value, &item::value))
        return false;
    return !cx::starts_with(values, suffix, equal, &item::value);
}

static_assert(test_sequences());
static_assert(test_input());
static_assert(test_projections());

}

int main()
{
    assert(test_sequences());
    assert(test_input());
    assert(test_projections());
}

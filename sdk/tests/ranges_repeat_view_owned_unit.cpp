// SPDX-License-Identifier: Apache-2.0
#include <cx/ranges_repeat_view.hpp>

#include <cassert>
#include <concepts>
#include <iterator>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

namespace {
using int_view = cx::ranges::repeat_view<int>;
static_assert(std::ranges::view<int_view>);
static_assert(std::ranges::random_access_range<int_view>);
static_assert(std::ranges::random_access_range<const int_view>);
static_assert(std::ranges::sized_range<const int_view>);
static_assert(std::ranges::common_range<int_view>);
static_assert(!std::ranges::borrowed_range<int_view>);
static_assert(std::same_as<std::ranges::range_reference_t<int_view>, const int&>);
static_assert(std::sized_sentinel_for<std::ranges::sentinel_t<int_view>,
                                      std::ranges::iterator_t<int_view>>);

constexpr bool finite_repeat()
{
    auto view = cx::views::repeat(42, 4);
    auto first = view.begin();
    auto last = view.end();
    if (view.size() != 4 || last - first != 4 || *first != 42)
        return false;
    if (std::addressof(*first) != std::addressof(first[2]))
        return false;
    auto it = 2 + first;
    if (it - first != 2 || *it-- != 42 || it != first + 1)
        return false;
    it += 3;
    if (it != last || *--it != 42)
        return false;
    it -= 3;
    return it == first;
}
static_assert(finite_repeat());

constexpr bool empty_repeat()
{
    cx::ranges::repeat_view<int> empty(7, 0);
    int_view default_view;
    return empty.size() == 0 && empty.begin() == empty.end() &&
           std::ranges::empty(default_view);
}
static_assert(empty_repeat());

struct construct_only
{
    int value;
    constexpr explicit construct_only(int n) : value(n) {}
    constexpr construct_only(const construct_only&) = default;
    constexpr construct_only(construct_only&&) = default;
    construct_only& operator=(const construct_only&) = delete;
    construct_only& operator=(construct_only&&) = delete;
};
static_assert(std::ranges::view<cx::ranges::repeat_view<construct_only>>);

constexpr bool reconstructed_assignment()
{
    auto a = cx::views::repeat(construct_only(1), 2);
    auto b = cx::views::repeat(construct_only(3), 5);
    a = b;
    if (a.size() != 5 || a.begin()->value != 3)
        return false;
    b = std::move(a);
    return b.size() == 5 && b.begin()->value == 3;
}
static_assert(reconstructed_assignment());

void owned_value_and_iterators()
{
    auto view = [] {
        int local = 19;
        return cx::views::repeat(local, 3);
    }();
    const int* address = std::addressof(*view.begin());
    int count = 0;
    for (const int& value : view)
    {
        assert(value == 19);
        assert(std::addressof(value) == address);
        ++count;
    }
    assert(count == 3);

    auto copied = view;
    assert(std::addressof(*copied.begin()) != address);
    auto deduced = cx::ranges::repeat_view(8, 2);
    assert(deduced.size() == 2 && *deduced.begin() == 8);
}

void move_only_value()
{
    auto view = cx::views::repeat(std::make_unique<int>(31), 3);
    static_assert(!std::copy_constructible<decltype(view)>);
    static_assert(std::ranges::view<decltype(view)>);
    auto moved = std::move(view);
    const auto& constant = moved;
    const auto* address = std::addressof(*constant.begin());
    int count = 0;
    for (const auto& value : constant)
    {
        assert(*value == 31);
        assert(std::addressof(value) == address);
        ++count;
    }
    assert(count == 3);
    auto target = cx::views::repeat(std::make_unique<int>(4), 1);
    target = std::move(moved);
    assert(target.size() == 3 && **target.begin() == 31);
}
}

void ranges_repeat_view_owned_unit()
{
    owned_value_and_iterators();
    move_only_value();
}

int main() {
    ranges_repeat_view_owned_unit();
    return 0;
}

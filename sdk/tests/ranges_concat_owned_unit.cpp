// SPDX-License-Identifier: Apache-2.0
#include <cx/ranges_concat.hpp>

#include <array>
#include <cassert>
#include <concepts>
#include <forward_list>
#include <iterator>
#include <memory>
#include <ranges>
#include <sstream>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

template<class... R>
concept can_concat = requires(R&&... ranges) {
    cx::views::concat(std::forward<R>(ranges)...);
};

static_assert(!can_concat<>);
static_assert(!can_concat<int>);
static_assert(!can_concat<std::vector<int>&, std::vector<void*> &>);

constexpr bool constexpr_concat()
{
    int first[] = {1, 2};
    int empty[1] = {};
    int last[] = {3, 4};
    auto view = cx::views::concat(std::span<int>(empty, 0), first,
                                  std::span<int>(empty, 0), last,
                                  std::span<int>(empty, 0));
    if (view.size() != 4)
        return false;
    auto it = view.begin();
    auto saved = it++;
    if (*saved != 1 || *it != 2)
        return false;
    *it = 8;
    ++it;
    if (*it != 3 || first[1] != 8)
        return false;
    ++it;
    if (*it != 4)
        return false;
    ++it;
    return it == view.end();
}
static_assert(constexpr_concat());

constexpr bool constexpr_single_and_empty()
{
    std::array<int, 0> empty{};
    std::array<int, 2> values{5, 6};
    auto none = cx::views::concat(empty, empty);
    auto one = cx::views::concat(values);
    const auto& constant = one;
    return none.begin() == none.end() && none.size() == 0 &&
           constant.size() == 2 && *constant.begin() == 5;
}
static_assert(constexpr_single_and_empty());

void references_and_const()
{
    std::array<int, 2> first{1, 2};
    std::vector<int> second{3, 4};
    auto view = cx::views::concat(first, second);
    using V = decltype(view);
    static_assert(std::ranges::view<V>);
    static_assert(std::ranges::forward_range<V>);
    static_assert(std::ranges::forward_range<const V>);
    static_assert(std::ranges::sized_range<V>);
    static_assert(!std::ranges::borrowed_range<V>);
    static_assert(std::same_as<std::ranges::range_reference_t<V>, int&>);
    for (int& value : view)
        value *= 2;
    assert(first[0] == 2 && first[1] == 4);
    assert(second[0] == 6 && second[1] == 8);
    assert(view.size() == 4);

    const std::array<int, 1> readonly{9};
    auto mixed = cx::views::concat(first, readonly, second);
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(mixed)>, const int&>);
    auto it = mixed.begin();
    ++it;
    ++it;
    assert(std::addressof(*it) == readonly.data());

    std::array<short, 1> small{7};
    auto converted = cx::views::concat(small, first);
    static_assert(std::same_as<std::ranges::range_value_t<decltype(converted)>, int>);
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(converted)>, int>);
    assert(*converted.begin() == 7);
}

void owned_and_move_only()
{
    auto view = cx::views::concat(
        [] {
            std::vector<std::unique_ptr<int>> values;
            values.push_back(std::make_unique<int>(11));
            return values;
        }(),
        [] {
            std::vector<std::unique_ptr<int>> values;
            values.push_back(std::make_unique<int>(12));
            return values;
        }());
    using V = decltype(view);
    static_assert(std::ranges::view<V>);
    static_assert(!std::copy_constructible<V>);
    static_assert(std::same_as<std::ranges::range_reference_t<V>, std::unique_ptr<int>&>);
    static_assert(std::same_as<std::ranges::range_rvalue_reference_t<V>, std::unique_ptr<int>&&>);
    auto moved = std::move(view);
    auto it = moved.begin();
    auto value = std::ranges::iter_move(it);
    assert(*value == 11);
    ++it;
    assert(**it == 12);
    ++it;
    assert(it == moved.end());
}

void non_common_ranges()
{
    std::forward_list<int> values{1, 2, 99};
    auto counted = std::views::counted(values.begin(), 2);
    static_assert(!std::ranges::common_range<decltype(counted)>);
    std::array<int, 1> tail{3};
    auto forward = cx::views::concat(counted, tail);
    static_assert(std::ranges::forward_range<decltype(forward)>);
    static_assert(std::ranges::sized_range<decltype(forward)>);
    int expected = 1;
    for (int value : forward)
        assert(value == expected++);
    assert(expected == 4 && forward.size() == 3);

    std::istringstream stream("4 5");
    auto input = std::views::istream<int>(stream);
    auto combined = cx::views::concat(input, tail);
    static_assert(std::ranges::input_range<decltype(combined)>);
    static_assert(!std::ranges::forward_range<decltype(combined)>);
    static_assert(!std::ranges::sized_range<decltype(combined)>);
    static_assert(!std::ranges::range<const decltype(combined)>);
    std::array<int, 3> result{};
    std::size_t index = 0;
    for (int value : combined) {
        assert(index < result.size());
        result[index++] = value;
    }
    assert(index == 3 && (result == std::array<int, 3>{4, 5, 3}));
}

void empty_boundaries()
{
    std::vector<int> empty;
    std::vector<int> values{10, 20};
    auto view = cx::views::concat(empty, empty, values, empty, empty);
    auto a = view.begin();
    auto b = a;
    assert(a == b);
    ++a;
    assert(a != b && *b == 10 && *a == 20);
    ++a;
    assert(a == view.end());
    auto none = cx::views::concat(empty, empty);
    assert(none.begin() == none.end());
}

}

void ranges_concat_owned_unit()
{
    references_and_const();
    owned_and_move_only();
    non_common_ranges();
    empty_boundaries();
}

int main()
{
    ranges_concat_owned_unit();
    return 0;
}

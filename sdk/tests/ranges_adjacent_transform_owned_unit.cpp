// SPDX-License-Identifier: Apache-2.0
#include <cx/ranges_adjacent_transform.hpp>

#include <array>
#include <cassert>
#include <concepts>
#include <forward_list>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
struct difference
{
    constexpr int operator()(int a, int b) const { return b - a; }
};

constexpr bool constexpr_windows()
{
    std::array values{2, 5, 4, 10};
    auto view = std::views::adjacent_transform<2>(values, difference{});
    if (view.size() != 3) return false;
    auto it = view.begin();
    if (*it++ != 3 || *it++ != -1 || *it++ != 6) return false;
    return it == view.end();
}
static_assert(constexpr_windows());

struct bounded_forward_view : std::ranges::view_interface<bounded_forward_view>
{
    struct sentinel { int* end = nullptr; };
    int* first = nullptr;
    int* last = nullptr;

    constexpr bounded_forward_view() = default;
    constexpr bounded_forward_view(int* a, int* b) : first(a), last(b) {}
    constexpr int* begin() const { return first; }
    constexpr sentinel end() const { return {last}; }
    friend constexpr bool operator==(int* i, sentinel s) { return i == s.end; }
};

void check_short_ranges()
{
    std::vector<int> empty;
    std::vector<int> single{7};
    int calls = 0;
    auto f = [&calls](int a, int b) { ++calls; return a + b; };
    auto a = std::views::adjacent_transform<2>(empty, f);
    auto b = std::views::adjacent_transform<2>(single, f);
    assert(a.begin() == a.end() && a.size() == 0);
    assert(b.begin() == b.end() && b.size() == 0);
    assert(calls == 0);
}

void check_owned_and_lazy()
{
    int calls = 0;
    auto make_view = [&] {
        return std::views::adjacent_transform<2>(std::vector<int>{1, 4, 9},
            [&calls](int a, int b) { ++calls; return b - a; });
    };
    auto view = make_view();
    static_assert(std::ranges::forward_range<decltype(view)>);
    static_assert(std::ranges::sized_range<decltype(view)>);
    static_assert(!std::ranges::borrowed_range<decltype(view)>);
    auto moved = std::move(view);
    auto i = moved.begin();
    auto copy = i;
    assert(calls == 0 && moved.size() == 2);
    assert(*i == 3 && calls == 1);
    ++i;
    assert(i != copy && *i == 5 && *copy == 3);
    ++i;
    assert(i == moved.end());
    assert(calls == 3);
}

void check_forward_and_sentinel()
{
    std::forward_list<int> values{3, 8, 12};
    auto view = values | std::views::adjacent_transform<2>(difference{});
    static_assert(std::ranges::forward_range<decltype(view)>);
    static_assert(std::ranges::forward_range<const decltype(view)>);
    static_assert(!std::ranges::sized_range<decltype(view)>);
    auto const& cv = view;
    auto i = cv.begin();
    assert(*i++ == 5);
    assert(*i++ == 4);
    assert(i == cv.end());

    int data[]{4, 6, 9};
    auto distinct = std::views::adjacent_transform<2>(
        bounded_forward_view(data, data + 3), difference{});
    auto j = distinct.begin();
    assert(*j++ == 2 && *j++ == 3 && j == distinct.end());
    auto singleton = std::views::adjacent_transform<2>(
        bounded_forward_view(data, data + 1), difference{});
    assert(singleton.begin() == singleton.end());
}

void check_references_and_closure()
{
    std::array values{1, 2, 3};
    auto select = [](int& a, int&) -> int& { return a; };
    auto closure = std::views::adjacent_transform<2>(select);
    auto view = values | closure;
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(view)>, int&>);
    *view.begin() = 42;
    assert(values[0] == 42);
    auto second = values | std::views::pairwise_transform(difference{});
    auto i = second.begin();
    assert(*i++ == -40 && *i++ == 1 && i == second.end());
}
}

int main()
{
    check_short_ranges();
    check_owned_and_lazy();
    check_forward_and_sentinel();
    check_references_and_closure();
}

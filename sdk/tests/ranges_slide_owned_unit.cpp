// SPDX-License-Identifier: Apache-2.0
#include <ranges>

#include <array>
#include <cassert>
#include <forward_list>
#include <ranges>
#include <type_traits>

namespace {
constexpr bool contiguous_windows()
{
    std::array<int, 5> values{1, 2, 3, 4, 5};
    auto windows = values | std::views::slide(3);
    static_assert(std::ranges::forward_range<decltype(windows)>);
    if (windows.size() != 3) return false;
    auto it = windows.begin();
    auto first = *it;
    if (std::ranges::size(first) != 3 || *first.begin() != 1) return false;
    ++it;
    auto second = *it;
    *second.begin() = 20;
    if (values[1] != 20 || *std::ranges::next(first.begin()) != 20) return false;
    auto previous = it++;
    if (*(*previous).begin() != 20 || *(*it).begin() != 3) return false;
    ++it;
    return it == windows.end();
}
static_assert(contiguous_windows());

void forward_windows()
{
    std::forward_list<int> values{4, 5, 6, 7};
    auto windows = std::views::slide(values, 2);
    static_assert(std::ranges::forward_range<decltype(windows)>);
    auto it = windows.begin();
    auto copy = it;
    auto first = *it;
    assert(*first.begin() == 4);
    ++it;
    assert(*(*it).begin() == 5);
    assert(*(*copy).begin() == 4);
    ++it;
    assert(*(*it).begin() == 6);
    ++it;
    assert(it == windows.end());
}

void boundaries()
{
    std::array<int, 0> empty{};
    auto none = empty | std::views::slide(1);
    assert(none.begin() == none.end());
    assert(none.size() == 0);

    std::array<int, 2> values{8, 9};
    auto too_wide = values | std::views::slide(3);
    assert(too_wide.begin() == too_wide.end());
    assert(too_wide.size() == 0);
    auto exact = values | std::views::slide(2);
    assert(exact.size() == 1);
    auto it = exact.begin();
    assert(*(*it).begin() == 8);
    assert(++it == exact.end());
    auto singles = values | std::views::slide(1);
    assert(singles.size() == 2);
    for (auto window : singles) assert(std::ranges::distance(window) == 1);
}
}

int main()
{
    assert(contiguous_windows());
    forward_windows();
    boundaries();
}

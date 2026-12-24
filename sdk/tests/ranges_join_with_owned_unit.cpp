// SPDX-License-Identifier: Apache-2.0
#include <cx/ranges_join_with.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <forward_list>
#include <iterator>
#include <memory>
#include <ranges>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

template<class R, class P>
concept can_join_with = requires(R&& r, P&& p) {
    cx::views::join_with(std::forward<R>(r), std::forward<P>(p));
};

struct make_inner
{
    std::array<int, 2> operator()(int n) const { return {n, n}; }
};

using temporary_inners = decltype(std::views::transform(
    std::declval<std::array<int, 2>&>(), make_inner{}));
static_assert(!can_join_with<temporary_inners&, int>);
static_assert(!can_join_with<int, int>);
static_assert(!can_join_with<std::vector<std::vector<int>>&, std::vector<void*> &>);

constexpr bool constexpr_join()
{
    int a[] = {1, 2};
    int b[] = {3};
    int separator[] = {8, 9};
    std::array<std::span<int>, 4> outer{
        std::span<int>{}, a, std::span<int>{}, b};
    auto view = cx::views::join_with(outer, separator);
    constexpr int expected[] = {8, 9, 1, 2, 8, 9, 8, 9, 3};
    auto it = view.begin();
    for (int n : expected) {
        if (it == view.end() || *it != n)
            return false;
        ++it;
    }
    auto scalar = outer | cx::views::join_with(7);
    auto first = scalar.begin();
    auto saved = first++;
    return it == view.end() && *saved == 7 && *first == 1;
}
static_assert(constexpr_join());

std::string collect(auto&& range)
{
    std::string result;
    for (char c : range)
        result.push_back(c);
    return result;
}

void strings_and_boundaries()
{
    std::vector<std::string> empty;
    auto none = cx::views::join_with(empty, ',');
    assert(none.begin() == none.end());

    std::vector<std::string> one{"abc"};
    assert(collect(cx::views::join_with(one, std::string("|"))) == "abc");
    one[0].clear();
    assert(collect(cx::views::join_with(one, ',')) == "");

    std::vector<std::string> mixed{"", "ab", "", "c", ""};
    std::string delimiter = "::";
    assert(collect(cx::views::join_with(mixed, delimiter)) == "::ab::::c::");
    assert(collect(mixed | cx::views::join_with(',')) == ",ab,,c,");
    assert(collect(cx::views::join_with(mixed, std::string{})) == "abc");

    std::vector<std::string> blanks(4);
    assert(collect(cx::views::join_with(blanks, '-')) == "---");
    assert(collect(cx::views::join_with(blanks, std::string{})) == "");
}

void references_and_const()
{
    std::vector<std::vector<int>> outer{{1, 2}, {}, {3}};
    std::vector<int> delimiter{8, 9};
    auto view = cx::views::join_with(outer, delimiter);
    using V = decltype(view);
    static_assert(std::ranges::view<V>);
    static_assert(std::ranges::forward_range<V>);
    static_assert(std::ranges::forward_range<const V>);
    static_assert(!std::ranges::random_access_range<V>);
    static_assert(!std::ranges::borrowed_range<V>);
    static_assert(std::same_as<std::ranges::range_reference_t<V>, int&>);

    auto it = view.begin();
    auto saved = it++;
    assert(*saved == 1 && *it == 2 && saved != it);
    *it = 20;
    ++it;
    assert(std::addressof(*it) == delimiter.data());
    *it = 80;
    ++it;
    assert(*it == 9);
    ++it;
    assert(*it == 80);
    ++it;
    ++it;
    assert(*it == 3);
    ++it;
    assert(it == view.end());
    assert(outer[0][1] == 20 && delimiter[0] == 80);

    const auto& constant_view = view;
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(constant_view)>, int&>);
    assert(*constant_view.begin() == 1);
    const auto& const_outer = outer;
    const auto& const_delimiter = delimiter;
    auto readonly = cx::views::join_with(const_outer, const_delimiter);
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(readonly)>, const int&>);

    auto converted = cx::views::join_with(outer, std::array<short, 1>{4});
    static_assert(std::same_as<std::ranges::range_value_t<decltype(converted)>, int>);
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(converted)>, int>);
    assert(*converted.begin() == 1);
}

void forward_and_noncommon()
{
    std::forward_list<std::forward_list<int>> outer{{1, 2, 99}, {}, {3, 99}};
    auto inner_views = outer | std::views::transform([](auto& inner) {
        return std::views::counted(inner.begin(),
            inner.empty() ? 0 : (*inner.begin() == 1 ? 2 : 1));
    });
    // The transform yields temporary inner views, which are outside the subset.
    static_assert(!can_join_with<decltype(inner_views)&, int>);

    std::forward_list<std::forward_list<int>> lists{{1, 2}, {}, {3}};
    std::forward_list<int> separators{7, 8, 99};
    auto pattern = std::views::counted(separators.begin(), 2);
    static_assert(!std::ranges::common_range<decltype(pattern)>);
    auto view = cx::views::join_with(lists, pattern);
    constexpr std::array expected{1, 2, 7, 8, 7, 8, 3};
    assert(std::ranges::equal(view, expected));

    std::vector<std::span<int>> spans;
    int values[] = {4, 5, 6};
    spans.emplace_back(values, 2);
    spans.emplace_back();
    spans.emplace_back(values + 2, 1);
    auto counted_outer = std::ranges::subrange(std::counted_iterator(spans.begin(), 3), std::default_sentinel);
    static_assert(!std::ranges::common_range<decltype(counted_outer)>);
    auto joined = cx::views::join_with(counted_outer, 0);
    assert(std::ranges::equal(joined, std::array{4, 5, 0, 0, 6}));
}

void ownership_and_pipelines()
{
    auto owned = cx::views::join_with(
        std::vector<std::vector<int>>{{1}, {}, {2, 3}}, std::vector<int>{4, 5});
    static_assert(std::ranges::view<decltype(owned)>);
    assert(std::ranges::equal(owned, std::array{1, 4, 5, 4, 5, 2, 3}));
    auto moved = std::move(owned);
    assert(std::ranges::equal(moved, std::array{1, 4, 5, 4, 5, 2, 3}));

    std::vector<std::string> words{"a", "b", "c"};
    auto reusable = cx::views::join_with(std::string("--"));
    assert(collect(words | reusable) == "a--b--c");
    assert(collect(words | reusable) == "a--b--c");
    auto borrowed_pattern = std::string("+");
    auto borrowed = cx::views::join_with(borrowed_pattern);
    borrowed_pattern[0] = '/';
    assert(collect(words | borrowed) == "a/b/c");
    assert(collect(words | cx::views::join_with(':')) == "a:b:c");
    assert(collect(words | std::views::join_with(':')) == "a:b:c");
    cx::ranges::join_with_view direct(words, std::string("::"));
    assert(collect(direct) == "a::b::c");

    auto move_only = cx::views::join_with(
        [] {
            std::vector<std::vector<std::unique_ptr<int>>> result(2);
            result[0].push_back(std::make_unique<int>(1));
            result[1].push_back(std::make_unique<int>(2));
            return result;
        }(),
        [] {
            std::vector<std::unique_ptr<int>> result;
            result.push_back(std::make_unique<int>(9));
            return result;
        }());
    auto it = move_only.begin();
    assert(**it == 1);
    ++it;
    assert(**it == 9);
    ++it;
    assert(**it == 2);
    ++it;
    assert(it == move_only.end());
}

} // namespace

void ranges_join_with_owned_unit()
{
    strings_and_boundaries();
    references_and_const();
    forward_and_noncommon();
    ownership_and_pipelines();
}

int main()
{
    ranges_join_with_owned_unit();
    return 0;
}

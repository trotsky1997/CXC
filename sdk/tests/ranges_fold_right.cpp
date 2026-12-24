// SPDX-License-Identifier: Apache-2.0
#include <cx/ranges_fold_right.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

namespace {

struct bidirectional_it {
    using value_type = int;
    using difference_type = std::ptrdiff_t;
    using iterator_concept = std::bidirectional_iterator_tag;
    using iterator_category = std::bidirectional_iterator_tag;

    const int* p = nullptr;
    constexpr const int& operator*() const { return *p; }
    constexpr bidirectional_it& operator++() { ++p; return *this; }
    constexpr bidirectional_it operator++(int) { auto old = *this; ++*this; return old; }
    constexpr bidirectional_it& operator--() { --p; return *this; }
    constexpr bidirectional_it operator--(int) { auto old = *this; --*this; return old; }
    friend constexpr bool operator==(bidirectional_it, bidirectional_it) = default;
};

struct sentinel {
    const int* p = nullptr;
    friend constexpr bool operator==(bidirectional_it it, sentinel end) { return it.p == end.p; }
};

struct non_common_range {
    const int* first;
    const int* last;
    constexpr bidirectional_it begin() const { return {first}; }
    constexpr sentinel end() const { return {last}; }
};

static_assert(std::ranges::bidirectional_range<non_common_range>);
static_assert(!std::ranges::common_range<non_common_range>);

struct subtract {
    constexpr int operator()(int element, int acc) const { return element - acc; }
};

constexpr bool empty_single_cases()
{
    const int values[] = {7};
    non_common_range empty{values, values};
    non_common_range single{values, values + 1};
    int calls = 0;
    auto f = [&calls](int x, int y) { ++calls; return x - y; };
    auto a = cx::ranges::fold_right(empty, 9, f);
    auto b = cx::ranges::fold_right_last(empty.begin(), empty.end(), f);
    auto c = cx::ranges::fold_right(single.begin(), single.end(), 9, f);
    auto d = cx::ranges::fold_right_last(single, f);
    return a == 9 && !b && c == -2 && d && *d == 7 && calls == 1;
}

constexpr bool order_cases()
{
    const int values[] = {10, 3, 2};
    non_common_range range{values, values + 3};
    return cx::ranges::fold_right(range, 1, subtract{}) == 8 &&
           cx::ranges::fold_right(range.begin(), range.end(), 1, subtract{}) == 8 &&
           cx::ranges::fold_right_last(range, subtract{}) == std::optional<int>(9) &&
           cx::ranges::fold_right_last(range.begin(), range.end(), subtract{}) == std::optional<int>(9);
}

struct widen {
    constexpr long operator()(int element, int acc) const { return element + acc; }
    constexpr long operator()(int element, short acc) const { return element + acc; }
    constexpr long operator()(int element, long acc) const { return element + acc; }
};

constexpr bool conversion_cases()
{
    const int values[] = {1, 2, 3};
    const int* first = values;
    auto result = cx::fold_right(first, values + 3, short{4}, widen{});
    auto empty = cx::fold_right(first, first, short{4}, widen{});
    return result == 10 && empty == 4;
}

static_assert(std::same_as<decltype(cx::fold_right(std::declval<std::array<int, 3>&>(),
    short{}, widen{})), long>);
static_assert(std::same_as<decltype(cx::fold_right_last(std::declval<std::array<int, 3>&>(),
    widen{})), std::optional<long>>);
static_assert(empty_single_cases());
static_assert(order_cases());
static_assert(conversion_cases());

struct move_sum {
    std::unique_ptr<int> operator()(int element, std::unique_ptr<int> acc) const
    {
        *acc += element;
        return acc;
    }
};

bool move_only_cases()
{
    const int values[] = {1, 2, 3};
    auto result = cx::ranges::fold_right(values, std::make_unique<int>(4), move_sum{});
    auto empty = cx::ranges::fold_right(values, values, std::make_unique<int>(5), move_sum{});
    return result && *result == 10 && empty && *empty == 5;
}

bool proxy_cases()
{
    std::vector<bool> values{true, false, true};
    auto count = [](bool element, int acc) { return acc + int(element); };
    auto result = cx::ranges::fold_right(values, 0, count);
    auto last = cx::ranges::fold_right_last(values, [](bool element, bool acc) {
        return element != acc;
    });
    return result == 2 && last && !*last;
}

}

int main()
{
    return empty_single_cases() && order_cases() && conversion_cases() &&
           move_only_cases() && proxy_cases() ? 0 : 1;
}

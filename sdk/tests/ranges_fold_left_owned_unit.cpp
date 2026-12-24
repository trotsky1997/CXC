// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <cx/ranges_fold_left.hpp>

#include <cassert>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

namespace {

struct sentinel {
    const int* end;
    friend constexpr bool operator==(const int* p, sentinel s) { return p == s.end; }
};

struct subtract {
    constexpr long operator()(long a, int b) const { return a - b; }
};

struct move_acc {
    int value;
    constexpr explicit move_acc(int n) : value(n) {}
    move_acc(const move_acc&) = delete;
    constexpr move_acc(move_acc&&) = default;
    constexpr move_acc& operator=(move_acc&&) = default;
};

struct move_fn {
    int calls = 0;
    constexpr move_fn() = default;
    move_fn(const move_fn&) = delete;
    constexpr move_fn(move_fn&&) = default;
    constexpr move_acc operator()(move_acc a, int b) & {
        ++calls;
        a.value += b;
        return a;
    }
};

constexpr bool basic_cases()
{
    int values[] = {10, 2, 3};
    auto range = std::ranges::subrange(values, sentinel{values + 3});
    auto empty = std::ranges::subrange(values, sentinel{values});
    auto one = std::ranges::subrange(values, sentinel{values + 1});
    if (cx::ranges::fold_left(range, 20L, subtract{}) != 5) return false;
    if (cx::fold_left(values, sentinel{values + 3}, 20L, subtract{}) != 5) return false;
    if (cx::fold_left(empty, 20L, subtract{}) != 20) return false;
    if (cx::fold_left_first(empty, subtract{}).has_value()) return false;
    auto result = cx::ranges::fold_left_first(values, sentinel{values + 3}, subtract{});
    static_assert(std::is_same_v<decltype(result), std::optional<long>>);
    if (!result || *result != 5) return false;
    auto single = cx::fold_left_first(one, subtract{});
    return single && *single == 10;
}

static_assert(basic_cases());

constexpr bool move_cases()
{
    int values[] = {1, 2, 3};
    auto result = cx::fold_left(values, move_acc{4}, move_fn{});
    return result.value == 10;
}

static_assert(move_cases());

struct count_fn {
    int* calls;
    std::unique_ptr<int> factor;
    int operator()(int a, int b) & {
        ++*calls;
        return a + b * *factor;
    }
};

void runtime_cases()
{
    int values[] = {1, 2, 3};
    int calls = 0;
    auto result = cx::fold_left_first(values, count_fn{&calls, std::make_unique<int>(2)});
    assert(result && *result == 11);
    assert(calls == 2);
    calls = 0;
    auto empty = cx::fold_left_first(values, values, count_fn{&calls, std::make_unique<int>(2)});
    assert(!empty && calls == 0);
    auto ptr = cx::fold_left(values, std::make_unique<int>(4),
        [](std::unique_ptr<int> p, int n) { *p += n; return p; });
    assert(ptr && *ptr == 10);
}

}

int main()
{
    assert(basic_cases());
    assert(move_cases());
    runtime_cases();
    int values[] = {10, 2, 3};
    assert(std::ranges::fold_left(values, 20L, subtract{}) == 5);
    auto first = std::ranges::fold_left_first(values, subtract{});
    assert(first && *first == 5);
}

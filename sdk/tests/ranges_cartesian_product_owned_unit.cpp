// SPDX-License-Identifier: Apache-2.0
#include <ranges>

#include <array>
#include <cassert>
#include <forward_list>
#include <memory>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
namespace r = std::ranges;
namespace v = std::views;

constexpr bool product_order()
{
    std::array a{1, 2};
    std::array b{3, 4, 5};
    auto product = v::cartesian_product(a, b);
    constexpr std::array expected{std::pair{1, 3}, std::pair{1, 4}, std::pair{1, 5},
                                  std::pair{2, 3}, std::pair{2, 4}, std::pair{2, 5}};
    auto it = product.begin();
    for (auto [x, y] : expected) {
        if (it == product.end())
            return false;
        auto [first, second] = *it;
        if (first != x || second != y)
            return false;
        ++it;
    }
    return it == product.end();
}

constexpr bool empty_products()
{
    std::array<int, 0> empty{};
    std::array values{1, 2};
    auto a = v::cartesian_product(empty, values);
    auto b = v::cartesian_product(values, empty);
    auto c = v::cartesian_product(empty, empty);
    return a.begin() == a.end() && b.begin() == b.end() && c.begin() == c.end();
}

static_assert(product_order());
static_assert(empty_products());
using borrowed_product = decltype(v::cartesian_product(
    std::declval<std::array<int, 2>&>(), std::declval<std::array<int, 3>&>()));
static_assert(r::view<borrowed_product>);
static_assert(r::forward_range<borrowed_product>);
static_assert(r::forward_range<const borrowed_product>);
static_assert(std::same_as<r::range_reference_t<borrowed_product>, std::tuple<int&, int&>>);
static_assert(!r::borrowed_range<borrowed_product>);

void test_owned_product()
{
    auto product = v::cartesian_product(std::vector{1, 2}, std::vector{3, 4});
    auto first = product.begin();
    auto copy = first;
    auto previous = first++;
    assert(previous == copy);
    assert(first != copy);
    assert(std::get<1>(*first) == 4);
    ++first;
    assert(std::get<0>(*first) == 2 && std::get<1>(*first) == 3);

    auto owned = v::cartesian_product(std::vector<std::unique_ptr<int>>{}, std::vector{7});
    assert(owned.begin() == owned.end());
    std::vector<std::unique_ptr<int>> values;
    values.emplace_back(std::make_unique<int>(9));
    auto moved = v::cartesian_product(std::move(values), std::vector{8});
    auto [p, n] = *moved.begin();
    assert(*p == 9 && n == 8);
}

void test_borrowed_product()
{
    std::forward_list<int> a{1, 2};
    std::forward_list<int> b{3, 4};
    auto product = v::cartesian_product(a, b);
    auto [x, y] = *product.begin();
    x = 5;
    y = 6;
    assert(a.front() == 5 && b.front() == 6);
    const auto& constant_view = product;
    auto [cx, cy] = *constant_view.begin();
    assert(cx == 5 && cy == 6);
    int count = 0;
    for (auto pair : constant_view) {
        (void)pair;
        ++count;
    }
    assert(count == 4);
}

void test_non_common_ranges()
{
    int a[]{1, 2, 3};
    int b[]{4, 5, 6};
    auto first = a | v::take_while([](int n) { return n < 3; });
    auto second = b | v::take_while([](int n) { return n < 6; });
    static_assert(!r::common_range<decltype(first)>);
    auto product = v::cartesian_product(first, second);
    int count = 0;
    for (auto [x, y] : product) {
        assert(x >= 1 && x <= 2 && y >= 4 && y <= 5);
        ++count;
    }
    assert(count == 4);
}
}

int main()
{
    assert(product_order());
    assert(empty_products());
    test_owned_product();
    test_borrowed_product();
    test_non_common_ranges();
}

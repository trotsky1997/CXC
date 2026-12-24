// SPDX-License-Identifier: Apache-2.0
#include <ranges>
#include <array>
#include <concepts>
#include <ranges>
#include <tuple>
#include <utility>

namespace cx::tests {

constexpr bool ranges_zip_arrays() {
    int a[] = {1, 2, 3, 4};
    int b[] = {10, 20};
    auto zipped = std::views::zip(a, b);
    static_assert(std::ranges::forward_range<decltype(zipped)>);
    static_assert(std::ranges::sized_range<decltype(zipped)>);
    static_assert(std::ranges::borrowed_range<decltype(zipped)>);
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(zipped)>,
                               std::tuple<int&, int&>>);
    if (zipped.size() != 2) return false;
    auto i = zipped.begin();
    auto old = i++;
    if (std::get<0>(*old) != 1 || std::get<1>(*i) != 20) return false;
    std::get<0>(*i) = 42;
    ++i;
    if (i != zipped.end() || a[1] != 42) return false;
    int empty[1] = {};
    auto zero = std::views::zip(a, std::views::take(empty, 0));
    return zero.size() == 0 && zero.begin() == zero.end();
}


constexpr bool ranges_zip_transforms() {
    int a[] = {1, 2, 3};
    int b[] = {4, 5};
    auto doubled = a | std::views::transform([](int x) { return x * 2; });
    auto refs = b | std::views::transform([](int& x) -> int& { return x; });
    auto zipped = std::views::zip(std::move(doubled), std::move(refs));
    static_assert(std::ranges::forward_range<decltype(zipped)>);
    if (zipped.size() != 2) return false;
    int sum = 0;
    for (auto [x, y] : zipped) {
        sum += x + y;
        y += 1;
    }
    return sum == 15 && b[0] == 5 && b[1] == 6;
}

constexpr bool ranges_zip_owned() {
    int a[] = {7, 8, 9};
    auto zipped = std::views::zip(std::array<int, 2>{3, 4}, a);
    if (zipped.size() != 2) return false;
    auto moved = std::move(zipped);
    auto i = moved.begin();
    if (std::get<0>(*i) != 3 || std::get<1>(*i) != 7) return false;
    std::get<0>(*i) = 11;
    return std::get<0>(*moved.begin()) == 11;
}

constexpr bool ranges_zip_const() {
    const int a[] = {2, 3};
    const int b[] = {4, 5, 6};
    const auto zipped = std::views::zip(a, b);
    static_assert(std::ranges::input_range<decltype(zipped)>);
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(zipped)>,
                               std::tuple<const int&, const int&>>);
    return zipped.size() == 2 && std::get<1>(*zipped.begin()) == 4;
}

static_assert(ranges_zip_arrays());
static_assert(ranges_zip_transforms());
static_assert(ranges_zip_owned());
static_assert(ranges_zip_const());
static_assert(std::ranges::empty(std::views::zip()));

// Entry point for the project's unit-test runner.
bool ranges_zip_owned_unit() {
    return ranges_zip_arrays() && ranges_zip_transforms() &&
           ranges_zip_owned() && ranges_zip_const();
}

}
int main() { return cx::tests::ranges_zip_owned_unit() ? 0 : 1; }

// SPDX-License-Identifier: Apache-2.0
#include <ranges>

#include <concepts>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>

namespace {
constexpr void check(bool condition) {
    if (!condition) __builtin_trap();
}

constexpr bool lvalue_test() {
    int values[] = {4, 7, 9};
    auto enumerated = values | std::views::enumerate;
    static_assert(std::ranges::forward_range<decltype(enumerated)>);
    static_assert(std::ranges::borrowed_range<decltype(enumerated)>);
    static_assert(std::same_as<decltype(std::get<0>(*enumerated.begin())),
        std::ranges::range_difference_t<decltype(enumerated)>&&>);
    int count = 0;
    for (auto [index, value] : enumerated) {
        check(index == count);
        value += static_cast<int>(index);
        ++count;
    }
    check(count == 3 && values[0] == 4 && values[1] == 8 && values[2] == 11);
    auto it = enumerated.begin();
    ++it;
    check(std::get<0>(*it) == 1 && std::get<1>(*it) == 8);
    return true;
}

constexpr bool transformed_test() {
    int values[] = {2, 3, 5};
    auto transformed = values | std::views::transform([](int n) { return n * 2; });
    auto enumerated = std::views::enumerate(transformed);
    int total = 0;
    for (auto [index, value] : enumerated)
        total += static_cast<int>(index) + value;
    check(total == 23);
    return true;
}

constexpr bool empty_test() {
    int values[] = {1};
    auto empty = std::ranges::subrange(values, values);
    auto enumerated = empty | std::views::enumerate;
    check(enumerated.begin() == enumerated.end());
    int visits = 0;
    for (auto entry : enumerated) {
        (void)entry;
        ++visits;
    }
    check(visits == 0);
    return true;
}

constexpr bool owned_test() {
    auto make_owned = [] {
        int values[] = {10, 20, 30};
        struct owned_values {
            int elements[3];
            constexpr int* begin() { return elements; }
            constexpr int* end() { return elements + 3; }
        };
        return std::views::enumerate(owned_values{ {values[0], values[1], values[2]} });
    };
    auto enumerated = make_owned();
    static_assert(!std::ranges::borrowed_range<decltype(enumerated)>);
    auto it = enumerated.begin();
    auto [index, value] = *it;
    check(index == 0 && value == 10);
    value = 42;
    check(std::get<1>(*enumerated.begin()) == 42);
    return true;
}

static_assert(lvalue_test());
static_assert(transformed_test());
static_assert(empty_test());
static_assert(owned_test());
}

void ranges_enumerate_owned_unit() {
    check(lvalue_test());
    check(transformed_test());
    check(empty_test());
    check(owned_test());
}
int main() { ranges_enumerate_owned_unit(); }

// SPDX-License-Identifier: Apache-2.0
#include <cctype>
#include <tuple>
#include <type_traits>
#include <utility>

struct Sum {
    constexpr int operator()(int a, int b) const noexcept { return a + b; }
};
struct Item {
    int value;
    explicit Item(int n) : value(n) {}
    Item(const Item&) = delete;
    Item(Item&& source) noexcept : value(source.value) { source.value = 0; }
};
constexpr bool layout() {
    constexpr std::tuple<int, int, int> fields{13, 14, 15};
    return std::apply([](const auto&... d) { return (d + ...); }, fields) == 42;
}
static_assert(layout());
constexpr bool wide_layout() {
    std::tuple<int,int,int,int,int,int,int,int,int,int> ten;
    if (std::get<9>(ten) != 0) return false;
    // The build-artifact wire descriptor maps all 16 fields in declaration order.
    const auto fields = std::make_tuple(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16);
    static_assert(std::tuple_size_v<decltype(fields)> == 16);
    return std::get<15>(fields) == 16 &&
        std::apply([](const auto&... d) { return (d + ...); }, fields) == 136;
}
static_assert(wide_layout());
static_assert(noexcept(std::apply(Sum{}, std::declval<const std::tuple<int, int>&>())));
int main() {
    if (std::apply([]() { return 42; }, std::tuple<>{}) != 42) return 1;
    int end = 0;
    auto refs = std::tie(end,end,end,end,end,end,end,end,end,end,end,end,end,end,end,end);
    std::get<15>(refs) = 42;
    if (end != 42) return 10;
    auto pair = std::pair<int, int>{17, 25};
    if (std::apply(Sum{}, pair) != 42) return 2;
    int a = 15, b = 27;
    auto& ref = std::apply([](int& x, int&) -> int& { return x; }, std::tie(a, b));
    if (&ref != &a) return 3;
    auto data = std::make_tuple(11, 13, 18);
    int total = 0;
    std::apply([&](const auto&... field) { ((total += field), ...); }, data);
    if (total != 42) return 4;
    std::tuple<Item> item(Item(42));
    if (std::apply([](Item value) { return value.value; }, std::move(item)) != 42 ||
        std::get<0>(item).value != 0) return 5;
    for (int c = -1; c <= 255; ++c) {
        if (bool(std::isupper(c)) != (c >= 'A' && c <= 'Z')) return 6;
        if (bool(std::islower(c)) != (c >= 'a' && c <= 'z')) return 7;
        if (bool(std::isalpha(c)) != bool(std::isupper(c) || std::islower(c))) return 8;
        if (bool(std::ispunct(c)) != ((c >= 33 && c <= 47) || (c >= 58 && c <= 64) ||
                                      (c >= 91 && c <= 96) || (c >= 123 && c <= 126))) return 9;
    }
    return 42;
}

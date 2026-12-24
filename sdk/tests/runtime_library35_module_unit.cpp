// SPDX-License-Identifier: Apache-2.0
import std;

int main() {
    const int minimum = (std::numeric_limits<int>::min)();
    if (cx::integer_magnitude(minimum) != static_cast<unsigned int>(__INT_MAX__) + 1u)
        return 1;
    const auto absolute = cx::checked_abs(minimum);
    if (absolute || absolute.error() != cx::integer_magnitude_error::overflow)
        return 2;
    std::array<int, 3> values{1, 2, 3};
    if (std::ranges::fold_left(values, 4, [](int a, int b) { return a + b; }) != 10)
        return 3;
    const auto first = cx::fold_left_first(values, [](int a, int b) { return a + b; });
    if (!first || *first != 6) return 4;
    std::array<int, 2> columns{4, 5};
    int count = 0;
    int sum = 0;
    for (auto [a, b] : std::views::cartesian_product(values, columns)) {
        ++count;
        sum += a * b;
    }
    if (count != 6 || sum != 54) return 5;
    if (std::nexttoward(1.0, 2.0L) != 1.0 + __DBL_EPSILON__)
        return 6;
    if (std::nexttowardf(1.0f, 2.0L) != 1.0f + __FLT_EPSILON__)
        return 7;
    return std::nexttowardl(1.0L, 2.0L) == 1.0L + __LDBL_EPSILON__ ? 0 : 8;
}

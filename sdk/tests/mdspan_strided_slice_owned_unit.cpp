// SPDX-License-Identifier: Apache-2.0
#include <mdspan>

namespace {
constexpr bool owned_strided_slice_unit() {
    int owned[18]{};
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 6; ++col)
            owned[row * 6 + col] = row * 10 + col;

    std::mdspan<int, std::extents<std::size_t, 3, 6>> view(owned);
    auto rows = std::submdspan(view, cx::range(1, 3), std::full_extent);
    if (rows.extent(0) != 2 || rows.extent(1) != 6) return false;
    if (rows(0, 0) != 10 || rows(1, 5) != 25) return false;

    auto every_other = std::submdspan(view, 1, std::strided_slice{1, 5, 2});
    if (every_other.extent(0) != 3 || every_other.stride(0) != 2) return false;
    if (every_other(0) != 11 || every_other(1) != 13 || every_other(2) != 15) return false;

    auto empty_at_end = std::submdspan(view, 2, std::strided_slice{6, 0, 3});
    return empty_at_end.extent(0) == 0;
}
static_assert(owned_strided_slice_unit());
}
int main() { return owned_strided_slice_unit() ? 0 : 1; }

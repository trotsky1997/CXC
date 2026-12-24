// SPDX-License-Identifier: Apache-2.0
#include <cx/mdspan_subview.hpp>

namespace {
constexpr bool owned_array_subview_unit() {
    int owned[24]{};
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 4; ++k)
                owned[i * 12 + j * 4 + k] = 100 * i + 10 * j + k;

    std::mdspan<int, std::extents<std::size_t, 2, 3, 4>> view(owned);
    auto plane = std::submdspan(view, 1, cx::range(1, 3), cx::range(1, 4));
    if (plane.rank() != 2 || plane.extent(0) != 2 || plane.extent(1) != 3) return false;
    if (plane.stride(0) != 4 || plane.stride(1) != 1) return false;
    if (plane(0, 0) != 111 || plane(1, 2) != 123) return false;

    auto slab = std::submdspan(view, std::full_extent, 1, cx::range(1, 4));
    if (slab.rank() != 2 || slab.extent(0) != 2 || slab.extent(1) != 3) return false;
    if (slab(0, 0) != 111 || slab(1, 2) != 123) return false;
    slab(1, 1) = 999;
    return owned[18] == 999;
}
static_assert(owned_array_subview_unit());
}
int main() { return owned_array_subview_unit() ? 0 : 1; }

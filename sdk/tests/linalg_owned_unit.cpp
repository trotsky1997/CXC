// SPDX-License-Identifier: Apache-2.0
#include <cx/linalg.hpp>
#include <linalg>
#include <cstddef>
#include <type_traits>

namespace {
namespace la = cx::linalg;
using vec3 = std::extents<std::size_t, 3>;
using mat23 = std::extents<std::size_t, 2, 3>;
using mat32 = std::extents<std::size_t, 3, 2>;
using mat22 = std::extents<std::size_t, 2, 2>;
using dyn2 = std::dextents<std::size_t, 2>;
using row23 = std::mdspan<int, mat23, std::layout_right>;
using col23 = std::mdspan<int, mat23, std::layout_left>;
using cvec3 = std::mdspan<const int, vec3>;
using mvec3 = std::mdspan<int, vec3>;
static_assert(la::detail::vector<cvec3>);
static_assert(la::detail::matrix<row23>);
static_assert(!la::detail::vector<row23>);
static_assert(std::is_same_v<decltype(la::dot(std::declval<cvec3>(), std::declval<cvec3>())), int>);

template<class X, class Y>
concept can_dot = requires(const X& x, const Y& y) { la::dot(x, y); };
template<class X, class Y>
concept can_copy = requires(const X& x, const Y& y) { la::copy(x, y); };
static_assert(!can_dot<row23, row23>);
static_assert(!can_copy<mvec3, cvec3>);
static_assert(!can_copy<row23, mvec3>);

constexpr bool vector_tests() {
    const int a[]{1, 2, 3};
    const int b[]{4, 5, 6};
    int out[3]{};
    cvec3 x(a), y(b);
    mvec3 z(out);
    la::copy(x, z);
    if (out[0] != 1 || out[1] != 2 || out[2] != 3) return false;
    la::scale(2, z);
    if (out[0] != 2 || out[1] != 4 || out[2] != 6) return false;
    la::scale(3, y, z);
    if (out[0] != 12 || out[1] != 15 || out[2] != 18) return false;
    la::add(x, y, z);
    if (out[0] != 5 || out[1] != 7 || out[2] != 9) return false;
    la::add(z, x, z);
    if (out[0] != 6 || out[1] != 9 || out[2] != 12) return false;
    if (la::dot(x, y) != 32 || la::vector_sum_of_squares(x) != 14) return false;
    std::linalg::copy(x, z);
    return std::linalg::dot(x, z) == 14;
}

constexpr bool matrix_tests() {
    const int a[]{1, 2, 3, 4, 5, 6};
    int column_storage[6]{};
    std::mdspan<const int, mat23> x(a);
    col23 y(column_storage);
    la::copy(x, y);
    if (column_storage[0] != 1 || column_storage[1] != 4 ||
        column_storage[2] != 2 || column_storage[3] != 5 ||
        column_storage[4] != 3 || column_storage[5] != 6) return false;
    la::scale(2, y);
    int sum_storage[6]{};
    row23 sum(sum_storage);
    la::add(x, y, sum);
    for (std::size_t i = 0; i < 2; ++i)
        for (std::size_t j = 0; j < 3; ++j)
            if (sum(i, j) != 3 * x(i, j)) return false;
    const int v[]{1, 2, 3};
    int result[2]{};
    la::matrix_vector_product(x, cvec3(v), std::mdspan<int, std::extents<std::size_t, 2>>(result));
    if (result[0] != 14 || result[1] != 32) return false;
    const int b[]{7, 9, 11, 8, 10, 12};
    std::mdspan<const int, mat32, std::layout_left> right(b);
    int product[4]{};
    std::mdspan<int, mat22, std::layout_left> out(product);
    la::matrix_product(x, right, out);
    return out(0, 0) == 58 && out(0, 1) == 64 &&
           out(1, 0) == 139 && out(1, 1) == 154;
}

constexpr bool dynamic_tests() {
    int a[]{1, 2, 3, 4, 5, 6};
    int b[]{1, 0, 0, 1, 1, 1};
    int c[4]{};
    std::mdspan<int, dyn2, std::layout_left> left(a, 2, 3);
    std::mdspan<int, dyn2> right(b, 3, 2);
    std::mdspan<int, dyn2> out(c, 2, 2);
    la::matrix_product(left, right, out);
    if (c[0] != 6 || c[1] != 8 || c[2] != 8 || c[3] != 10) return false;
    std::mdspan<int, std::dextents<std::size_t, 1>> v(a, 3);
    if (la::vector_sum_of_squares(v) != 14) return false;
    return true;
}

constexpr bool empty_tests() {
    std::mdspan<int, std::dextents<std::size_t, 1>> empty(nullptr, 0);
    la::copy(empty, empty);
    la::scale(2, empty);
    la::add(empty, empty, empty);
    if (la::dot(empty, empty) != 0 || la::vector_sum_of_squares(empty) != 0) return false;
    int output[]{9, 9, 9, 9};
    std::mdspan<int, dyn2> a(nullptr, 2, 0);
    std::mdspan<int, dyn2> b(nullptr, 0, 2);
    std::mdspan<int, dyn2> c(output, 2, 2);
    la::matrix_product(a, b, c);
    for (int value : output) if (value != 0) return false;
    int vector_output[]{9, 9};
    la::matrix_vector_product(a, empty,
        std::mdspan<int, std::dextents<std::size_t, 1>>(vector_output, 2));
    return vector_output[0] == 0 && vector_output[1] == 0;
}

constexpr bool stride_tests() {
    using mapping = std::layout_stride::mapping<mat23>;
    constexpr std::array<std::size_t, 2> strides{5, 1};
    constexpr mapping map(mat23{}, strides);
    int input[]{1, 2, 3, 99, 99, 4, 5, 6};
    int output[6]{};
    std::mdspan<int, mat23, std::layout_stride> x(input, map);
    row23 y(output);
    la::copy(x, y);
    for (int i = 0; i < 6; ++i) if (output[i] != i + 1) return false;
    la::scale(2, x, y);
    return output[5] == 12 && input[3] == 99 && input[4] == 99;
}

static_assert(vector_tests());
static_assert(matrix_tests());
static_assert(dynamic_tests());
static_assert(empty_tests());
static_assert(stride_tests());
}

int main() {
    if (!vector_tests()) return 1;
    if (!matrix_tests()) return 2;
    if (!dynamic_tests()) return 3;
    if (!empty_tests()) return 4;
    if (!stride_tests()) return 5;
    return 0;
}

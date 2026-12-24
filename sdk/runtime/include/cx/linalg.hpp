// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/linalg.hpp requires the freestanding SDK"
#endif
#include "mdspan.hpp"
#include <cstddef>
#include <exception>
#include <type_traits>
#include <utility>

namespace cx::linalg {
namespace detail {
template<class> inline constexpr bool is_mdspan = false;
template<class T, class E, class L, class A>
inline constexpr bool is_mdspan<std::mdspan<T, E, L, A>> = true;

template<class M>
concept view = is_mdspan<std::remove_cvref_t<M>>;
template<class M>
concept vector = view<M> && (std::remove_cvref_t<M>::rank() == 1);
template<class M>
concept matrix = view<M> && (std::remove_cvref_t<M>::rank() == 2);
template<class M>
concept operand = vector<M> || matrix<M>;

template<class M>
using value_type = typename std::remove_cvref_t<M>::value_type;
template<class M>
using reference = typename std::remove_cvref_t<M>::reference;

template<class A, class B>
concept writable_from = requires(const A& a, const B& b) {
    a(0) = b(0);
};

[[noreturn]] inline void extent_mismatch() noexcept {
    std::terminate();
}

template<view M>
constexpr std::size_t extent(const M& m, std::size_t dimension) noexcept {
    return cx::detail::md::cast<std::size_t>(m.extent(dimension));
}

template<view A, view B>
    requires (A::rank() == B::rank())
constexpr void require_same_shape(const A& a, const B& b) noexcept {
    for (std::size_t r = 0; r < A::rank(); ++r)
        if (extent(a, r) != extent(b, r)) extent_mismatch();
}

template<operand M, class F>
constexpr void for_each_index(const M& m, F&& f) {
    if constexpr (M::rank() == 1) {
        const auto n = extent(m, 0);
        for (std::size_t i = 0; i < n; ++i) f(i);
    } else {
        const auto rows = extent(m, 0);
        const auto columns = extent(m, 1);
        for (std::size_t i = 0; i < rows; ++i)
            for (std::size_t j = 0; j < columns; ++j) f(i, j);
    }
}
}

// All operations use logical indices and the supplied mdspan accessors.
// Shape mismatches terminate before any output element is modified.
// For elementwise operations, exact in-place aliasing is supported when the
// operation itself permits it. Other overlapping input/output ranges must not
// be used. Product outputs must not overlap either input.

template<detail::operand X, detail::operand Y>
    requires (X::rank() == Y::rank()) &&
    ((X::rank() == 1 && requires(const X& x, const Y& y) { y(0) = x(0); }) ||
     (X::rank() == 2 && requires(const X& x, const Y& y) { y(0, 0) = x(0, 0); }))
constexpr void copy(const X& x, const Y& y) {
    detail::require_same_shape(x, y);
    detail::for_each_index(x, [&](auto... i) { y(i...) = x(i...); });
}

template<class Scalar, detail::operand X, detail::operand Y>
    requires (X::rank() == Y::rank()) &&
    ((X::rank() == 1 && requires(const Scalar& s, const X& x, const Y& y) { y(0) = s * x(0); }) ||
     (X::rank() == 2 && requires(const Scalar& s, const X& x, const Y& y) { y(0, 0) = s * x(0, 0); }))
constexpr void scale(const Scalar& alpha, const X& x, const Y& y) {
    detail::require_same_shape(x, y);
    detail::for_each_index(x, [&](auto... i) { y(i...) = alpha * x(i...); });
}

template<class Scalar, detail::operand X>
    requires ((X::rank() == 1 && requires(const Scalar& s, const X& x) { x(0) = s * x(0); }) ||
              (X::rank() == 2 && requires(const Scalar& s, const X& x) { x(0, 0) = s * x(0, 0); }))
constexpr void scale(const Scalar& alpha, const X& x) {
    cx::linalg::scale(alpha, x, x);
}

template<detail::operand X, detail::operand Y, detail::operand Z>
    requires (X::rank() == Y::rank() && X::rank() == Z::rank()) &&
    ((X::rank() == 1 && requires(const X& x, const Y& y, const Z& z) { z(0) = x(0) + y(0); }) ||
     (X::rank() == 2 && requires(const X& x, const Y& y, const Z& z) { z(0, 0) = x(0, 0) + y(0, 0); }))
constexpr void add(const X& x, const Y& y, const Z& z) {
    detail::require_same_shape(x, y);
    detail::require_same_shape(x, z);
    detail::for_each_index(x, [&](auto... i) { z(i...) = x(i...) + y(i...); });
}

template<detail::vector X, detail::vector Y>
    requires requires(const X& x, const Y& y) { x(0) * y(0); }
constexpr auto dot(const X& x, const Y& y) {
    detail::require_same_shape(x, y);
    using result_type = std::remove_cvref_t<decltype(x(0) * y(0))>;
    result_type result{};
    const auto n = detail::extent(x, 0);
    for (std::size_t i = 0; i < n; ++i) result += x(i) * y(i);
    return result;
}

template<detail::vector X>
    requires requires(const X& x) { x(0) * x(0); }
constexpr auto vector_sum_of_squares(const X& x) {
    return cx::linalg::dot(x, x);
}

template<detail::matrix A, detail::vector X, detail::vector Y>
    requires requires(const A& a, const X& x, const Y& y) {
        y(0) = a(0, 0) * x(0);
    }
constexpr void matrix_vector_product(const A& a, const X& x, const Y& y) {
    const auto rows = detail::extent(a, 0);
    const auto inner = detail::extent(a, 1);
    if (inner != detail::extent(x, 0) || rows != detail::extent(y, 0))
        detail::extent_mismatch();
    using result_type = std::remove_cvref_t<decltype(a(0, 0) * x(0))>;
    for (std::size_t i = 0; i < rows; ++i) {
        result_type result{};
        for (std::size_t k = 0; k < inner; ++k) result += a(i, k) * x(k);
        y(i) = result;
    }
}

template<detail::matrix A, detail::matrix B, detail::matrix C>
    requires requires(const A& a, const B& b, const C& c) {
        c(0, 0) = a(0, 0) * b(0, 0);
    }
constexpr void matrix_product(const A& a, const B& b, const C& c) {
    const auto rows = detail::extent(a, 0);
    const auto inner = detail::extent(a, 1);
    const auto columns = detail::extent(b, 1);
    if (inner != detail::extent(b, 0) || rows != detail::extent(c, 0) ||
        columns != detail::extent(c, 1)) detail::extent_mismatch();
    using result_type = std::remove_cvref_t<decltype(a(0, 0) * b(0, 0))>;
    for (std::size_t i = 0; i < rows; ++i) {
        for (std::size_t j = 0; j < columns; ++j) {
            result_type result{};
            for (std::size_t k = 0; k < inner; ++k) result += a(i, k) * b(k, j);
            c(i, j) = result;
        }
    }
}
}

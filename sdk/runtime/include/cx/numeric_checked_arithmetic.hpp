// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <limits>
#include <type_traits>

#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
#include <expected>
#else
#include "expected.hpp"
#endif
#include <cx/saturating_arithmetic.hpp>

namespace cx {

template<class T>
concept checked_arithmetic_integer =
    std::integral<T> &&
    std::same_as<T, std::remove_cv_t<T>> &&
    !std::same_as<T, bool> &&
    !std::same_as<T, char> &&
    !std::same_as<T, wchar_t> &&
    !std::same_as<T, char8_t> &&
    !std::same_as<T, char16_t> &&
    !std::same_as<T, char32_t>;

using arithmetic_error = saturating_error;

namespace detail::checked_arithmetic {

template<class U>
struct signed_magnitude {
    U magnitude;
    bool negative;
};

template<class U, checked_arithmetic_integer T>
constexpr signed_magnitude<U> decompose(T value) noexcept {
    if constexpr (std::is_signed_v<T>) {
        if (value < 0) {
            // Negate only after moving the value away from the signed minimum.
            return {static_cast<U>(static_cast<U>(-(value + 1)) + U{1}), true};
        }
    }
    return {static_cast<U>(value), false};
}

template<checked_arithmetic_integer T>
constexpr auto limit(bool negative) noexcept -> std::make_unsigned_t<T> {
    using U = std::make_unsigned_t<T>;
    if (negative) {
        if constexpr (std::is_signed_v<T>) {
            return decompose<U>(std::numeric_limits<T>::min()).magnitude;
        } else {
            return U{0};
        }
    }
    return static_cast<U>(std::numeric_limits<T>::max());
}

template<checked_arithmetic_integer T>
constexpr auto compose(std::make_unsigned_t<T> magnitude, bool negative) noexcept
    -> std::expected<T, arithmetic_error> {
    if (magnitude == 0) return T{0};
    if (magnitude > limit<T>(negative)) {
        return std::unexpected(negative ? arithmetic_error::underflow : arithmetic_error::overflow);
    }
    if constexpr (std::is_signed_v<T>) {
        if (negative) {
            // magnitude - 1 is representable in T even for the signed minimum.
            return static_cast<T>(-static_cast<T>(magnitude - 1) - 1);
        }
    }
    return static_cast<T>(magnitude);
}

template<checked_arithmetic_integer T>
constexpr auto add_magnitudes(signed_magnitude<std::make_unsigned_t<T>> a,
                              signed_magnitude<std::make_unsigned_t<T>> b) noexcept
    -> std::expected<T, arithmetic_error> {
    using U = std::make_unsigned_t<T>;
    if (a.negative == b.negative) {
        const U bound = limit<T>(a.negative);
        if (a.magnitude > bound || b.magnitude > bound - a.magnitude) {
            return std::unexpected(a.negative ? arithmetic_error::underflow : arithmetic_error::overflow);
        }
        // The sum is bounded by the result type's limit.
        return compose<T>(static_cast<U>(a.magnitude + b.magnitude), a.negative);
    }
    if (a.magnitude >= b.magnitude) {
        return compose<T>(static_cast<U>(a.magnitude - b.magnitude), a.negative);
    }
    return compose<T>(static_cast<U>(b.magnitude - a.magnitude), b.negative);
}

} // namespace detail::checked_arithmetic

// The mathematical result must fit the common type of the operands.
// Operand signs are preserved until the result is formed.
template<checked_arithmetic_integer M, checked_arithmetic_integer N>
    requires (!std::same_as<M,N>)
constexpr auto checked_add(M m, N n) noexcept
    -> std::expected<std::common_type_t<M, N>, arithmetic_error> {
    using C = std::common_type_t<M, N>;
    using U = std::make_unsigned_t<C>;
    return detail::checked_arithmetic::add_magnitudes<C>(
        detail::checked_arithmetic::decompose<U>(m),
        detail::checked_arithmetic::decompose<U>(n));
}

template<checked_arithmetic_integer M, checked_arithmetic_integer N>
    requires (!std::same_as<M,N>)
constexpr auto checked_sub(M m, N n) noexcept
    -> std::expected<std::common_type_t<M, N>, arithmetic_error> {
    using C = std::common_type_t<M, N>;
    using U = std::make_unsigned_t<C>;
    auto b = detail::checked_arithmetic::decompose<U>(n);
    if (b.magnitude != 0) b.negative = !b.negative;
    return detail::checked_arithmetic::add_magnitudes<C>(
        detail::checked_arithmetic::decompose<U>(m), b);
}

template<checked_arithmetic_integer M, checked_arithmetic_integer N>
    requires (!std::same_as<M,N>)
constexpr auto checked_mul(M m, N n) noexcept
    -> std::expected<std::common_type_t<M, N>, arithmetic_error> {
    using C = std::common_type_t<M, N>;
    using U = std::make_unsigned_t<C>;
    const auto a = detail::checked_arithmetic::decompose<U>(m);
    const auto b = detail::checked_arithmetic::decompose<U>(n);
    if (a.magnitude == 0 || b.magnitude == 0) return C{0};
    const bool negative = a.negative != b.negative;
    const U bound = detail::checked_arithmetic::limit<C>(negative);
    if (a.magnitude > bound / b.magnitude) {
        return std::unexpected(negative ? arithmetic_error::underflow : arithmetic_error::overflow);
    }
    // The product is bounded by the result type's limit.
    return detail::checked_arithmetic::compose<C>(
        static_cast<U>(a.magnitude * b.magnitude), negative);
}

// Use the existing same-type saturating operations.
template<checked_arithmetic_integer T>
constexpr T saturating_add(T a, T b) noexcept { return add_sat(a,b); }
template<checked_arithmetic_integer T>
constexpr T saturating_sub(T a, T b) noexcept { return sub_sat(a,b); }
template<checked_arithmetic_integer T>
constexpr T saturating_mul(T a, T b) noexcept { return mul_sat(a,b); }

} // namespace cx

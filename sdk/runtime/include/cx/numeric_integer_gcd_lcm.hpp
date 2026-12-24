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

namespace cx {

template<class T>
concept gcd_lcm_integer =
    std::integral<T> &&
    std::same_as<T, std::remove_cv_t<T>> &&
    !std::same_as<T, bool> &&
    !std::same_as<T, char> &&
    !std::same_as<T, wchar_t> &&
    !std::same_as<T, char8_t> &&
    !std::same_as<T, char16_t> &&
    !std::same_as<T, char32_t>;

enum class lcm_error : unsigned char {
    overflow,
};

namespace detail::integer_gcd_lcm {

template<gcd_lcm_integer T>
constexpr std::make_unsigned_t<T> magnitude(T value) noexcept {
    using U = std::make_unsigned_t<T>;
    if constexpr (std::is_signed_v<T>) {
        if (value < 0) {
            return static_cast<U>(static_cast<U>(-(value + 1)) + U{1});
        }
    }
    return static_cast<U>(value);
}

template<class U>
constexpr U gcd_unsigned(U a, U b) noexcept {
    while (b != 0) {
        const U remainder = static_cast<U>(a % b);
        a = b;
        b = remainder;
    }
    return a;
}

} // namespace detail::integer_gcd_lcm

// The unsigned return type can represent the magnitude of a signed minimum.
template<gcd_lcm_integer M, gcd_lcm_integer N>
constexpr auto gcd(M m, N n) noexcept
    -> std::make_unsigned_t<std::common_type_t<M, N>> {
    using U = std::make_unsigned_t<std::common_type_t<M, N>>;
    const U a = static_cast<U>(detail::integer_gcd_lcm::magnitude(m));
    const U b = static_cast<U>(detail::integer_gcd_lcm::magnitude(n));
    return detail::integer_gcd_lcm::gcd_unsigned(a, b);
}

// The result is nonnegative and must fit the common type of the operands.
template<gcd_lcm_integer M, gcd_lcm_integer N>
constexpr auto checked_lcm(M m, N n) noexcept
    -> std::expected<std::common_type_t<M, N>, lcm_error> {
    using C = std::common_type_t<M, N>;
    using U = std::make_unsigned_t<C>;
    const U a = static_cast<U>(detail::integer_gcd_lcm::magnitude(m));
    const U b = static_cast<U>(detail::integer_gcd_lcm::magnitude(n));
    if (a == 0 || b == 0) {
        return C{0};
    }
    const U divisor = detail::integer_gcd_lcm::gcd_unsigned(a, b);
    const U reduced = static_cast<U>(a / divisor);
    constexpr U limit = static_cast<U>(std::numeric_limits<C>::max());
    if (reduced > limit / b) {
        return std::unexpected(lcm_error::overflow);
    }
    // The product is bounded by C's maximum, including after integer promotion.
    return static_cast<C>(reduced * b);
}

} // namespace cx

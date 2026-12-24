// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
#include <expected>
#else
#include "expected.hpp"
#endif

#include "math_roundeven.hpp"

namespace cx {

template<class T>
concept round_integral = std::integral<T> &&
    !std::same_as<std::remove_cv_t<T>, bool> &&
    !std::is_const_v<T> &&
    !std::is_volatile_v<T>;

template<class F>
concept round_floating_point =
    std::same_as<std::remove_cv_t<F>, float> ||
    std::same_as<std::remove_cv_t<F>, double>;

enum class round_to_integral_error {
    non_finite,
    overflow
};

[[nodiscard]] constexpr const char*
round_to_integral_error_message(round_to_integral_error error) noexcept {
    switch (error) {
    case round_to_integral_error::non_finite:
        return "floating-point value is not finite";
    case round_to_integral_error::overflow:
        return "rounded value is outside target integral range";
    }
    return "unknown round_to_integral error";
}

namespace detail::round_to_integral {

template<class F>
[[nodiscard]] constexpr bool is_finite_float(F value) noexcept {
    using float_type = std::remove_cv_t<F>;
    if constexpr (std::numeric_limits<float_type>::is_iec559 &&
                  std::same_as<float_type, float> &&
                  sizeof(float) == sizeof(std::uint32_t)) {
        const auto bits = std::bit_cast<std::uint32_t>(value);
        constexpr std::uint32_t exponent_mask = 0x7F800000u;
        return (bits & exponent_mask) != exponent_mask;
    } else if constexpr (std::numeric_limits<float_type>::is_iec559 &&
                         std::same_as<float_type, double> &&
                         sizeof(double) == sizeof(std::uint64_t)) {
        const auto bits = std::bit_cast<std::uint64_t>(value);
        constexpr std::uint64_t exponent_mask = 0x7FF0000000000000ull;
        return (bits & exponent_mask) != exponent_mask;
    } else {
        const float_type max_val = (std::numeric_limits<float_type>::max)();
        return value >= -max_val && value <= max_val;
    }
}

template<class F>
[[nodiscard]] inline F round_even_float(F value) noexcept {
    if constexpr (std::same_as<F, float>) {
        return ::roundevenf(value);
    } else {
        return ::roundeven(value);
    }
}

template<class F>
[[nodiscard]] consteval F power_of_two(int exp) noexcept {
    F result{1};
    for (int i = 0; i < exp; ++i) {
        result *= F{2};
    }
    return result;
}

template<class Int, class F>
[[nodiscard]] constexpr bool is_rounded_in_range(F rounded) noexcept {
    constexpr int int_digits = std::numeric_limits<Int>::digits;
    constexpr int float_digits = std::numeric_limits<F>::digits;
    constexpr int float_max_exp = std::numeric_limits<F>::max_exponent;

    if constexpr (int_digits <= float_digits) {
        // Every value in [min, max] is exactly representable in F.
        constexpr F min_val = static_cast<F>((std::numeric_limits<Int>::min)());
        constexpr F max_val = static_cast<F>((std::numeric_limits<Int>::max)());
        return rounded >= min_val && rounded <= max_val;
    } else {
        if constexpr (!std::is_signed_v<Int>) {
            if (rounded < F{0}) {
                return false;
            }
        } else if constexpr (int_digits < float_max_exp) {
            constexpr F lower_bound = -power_of_two<F>(int_digits);
            if constexpr ((std::numeric_limits<Int>::min)() < -(std::numeric_limits<Int>::max)()) {
                if (rounded < lower_bound) {
                    return false;
                }
            } else {
                if (rounded <= lower_bound) {
                    return false;
                }
            }
        }

        if constexpr (int_digits < float_max_exp) {
            // Comparing strictly against 2^int_digits avoids static_cast<F>(max)
            // rounding up to 2^int_digits and admitting an out-of-range value.
            constexpr F upper_exclusive = power_of_two<F>(int_digits);
            if (rounded >= upper_exclusive) {
                return false;
            }
        }

        return true;
    }
}

} // namespace detail::round_to_integral

// Round a finite float or double to the nearest integer (ties to even) and
// convert to Int only when the rounded result fits without narrowing UB.
template<round_integral Int, round_floating_point Float>
[[nodiscard]] std::expected<Int, round_to_integral_error>
round_to_integral(Float value) noexcept {
    using float_type = std::remove_cv_t<Float>;
    const float_type input = value;
    if (!detail::round_to_integral::is_finite_float(input)) {
        return std::unexpected(round_to_integral_error::non_finite);
    }

    const float_type rounded = detail::round_to_integral::round_even_float(input);
    if (!detail::round_to_integral::is_rounded_in_range<Int>(rounded)) {
        return std::unexpected(round_to_integral_error::overflow);
    }

    return static_cast<Int>(rounded);
}

} // namespace cx

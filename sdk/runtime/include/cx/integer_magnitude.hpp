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
concept magnitude_integer = std::integral<T> &&
    !std::same_as<std::remove_cv_t<T>, bool>;

enum class integer_magnitude_error {
    overflow
};

[[nodiscard]] const char* integer_magnitude_error_message(integer_magnitude_error error) noexcept;

// The unsigned result can represent the magnitude of every signed value,
// including the minimum value of the corresponding signed type.
template<magnitude_integer T>
[[nodiscard]] constexpr std::make_unsigned_t<T> integer_magnitude(T value) noexcept {
    using U = std::make_unsigned_t<T>;
    const U bits = static_cast<U>(value);
    if constexpr (std::is_signed_v<T>) {
        if (value < 0)
            return static_cast<U>(U{0} - bits);
    }
    return bits;
}

// Return the absolute value in the original type when it is representable.
// Unsigned inputs are returned unchanged.
template<magnitude_integer T>
[[nodiscard]] constexpr std::expected<T, integer_magnitude_error>
checked_abs(T value) noexcept {
    if constexpr (std::is_signed_v<T>) {
        if (value == (std::numeric_limits<T>::min)())
            return std::unexpected(integer_magnitude_error::overflow);
        if (value < 0)
            return static_cast<T>(-value);
    }
    return value;
}

} // namespace cx

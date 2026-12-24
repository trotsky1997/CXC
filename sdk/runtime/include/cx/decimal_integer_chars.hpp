// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "integer_magnitude.hpp"

#include <cstdint>
#include <limits>
#include <type_traits>

namespace cx {

enum class decimal_integer_errc {
    none,
    invalid_argument,
    result_out_of_range,
    insufficient_space
};

struct decimal_integer_to_chars_result {
    char* ptr;
    decimal_integer_errc ec;
};

struct decimal_integer_from_chars_result {
    const char* ptr;
    decimal_integer_errc ec;
};

namespace detail {

struct decimal_magnitude_result {
    const char* ptr;
    decimal_integer_errc ec;
    std::uintmax_t magnitude;
    bool negative;
};

decimal_integer_to_chars_result format_decimal_magnitude(
    char* first, char* last, std::uintmax_t magnitude, bool negative) noexcept;

decimal_magnitude_result parse_decimal_magnitude(
    const char* first, const char* last, std::uintmax_t positive_limit,
    std::uintmax_t negative_limit, bool allow_negative) noexcept;

} // namespace detail

// The caller supplies a valid half-open buffer range. No terminator is written.
// On insufficient space, the buffer is unchanged and ptr equals last.
template<magnitude_integer T>
[[nodiscard]] decimal_integer_to_chars_result
 to_decimal_chars(char* first, char* last, T value) noexcept {
    static_assert(std::numeric_limits<std::make_unsigned_t<T>>::digits <=
                  std::numeric_limits<std::uintmax_t>::digits);
    bool negative = false;
    if constexpr (std::is_signed_v<T>)
        negative = value < 0;
    return detail::format_decimal_magnitude(
        first, last, static_cast<std::uintmax_t>(integer_magnitude(value)), negative);
}

// Parse a decimal prefix. Only signed destinations accept a leading minus.
// Whitespace and a leading plus are invalid. On error, value is unchanged.
// Overflow consumes the entire digit sequence, and invalid input returns first.
template<magnitude_integer T>
    requires (!std::is_const_v<T> && !std::is_volatile_v<T>)
[[nodiscard]] decimal_integer_from_chars_result
from_decimal_chars(const char* first, const char* last, T& value) noexcept {
    using U = std::make_unsigned_t<T>;
    static_assert(std::numeric_limits<U>::digits <=
                  std::numeric_limits<std::uintmax_t>::digits);
    constexpr auto positive_limit = static_cast<std::uintmax_t>((std::numeric_limits<T>::max)());
    constexpr auto negative_limit = static_cast<std::uintmax_t>(
        integer_magnitude((std::numeric_limits<T>::min)()));
    const auto result = detail::parse_decimal_magnitude(
        first, last, positive_limit, negative_limit, std::is_signed_v<T>);
    if (result.ec != decimal_integer_errc::none)
        return {result.ptr, result.ec};
    if constexpr (std::is_signed_v<T>) {
        if (result.negative) {
            if (result.magnitude == negative_limit)
                value = (std::numeric_limits<T>::min)();
            else
                value = static_cast<T>(-static_cast<T>(result.magnitude));
            return {result.ptr, result.ec};
        }
    }
    value = static_cast<T>(result.magnitude);
    return {result.ptr, result.ec};
}

} // namespace cx

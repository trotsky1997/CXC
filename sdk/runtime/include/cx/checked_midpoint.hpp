// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <cstddef>
#include <limits>
#include <optional>
#include <type_traits>

#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
#include <span>
#else
#include "span.hpp"
#endif

namespace cx {

template<class T>
concept midpoint_integer = std::integral<T> &&
    !std::same_as<std::remove_cv_t<T>, bool> &&
    std::same_as<T, std::remove_cv_t<T>>;

// For an odd distance, round toward the first argument.
template<midpoint_integer T>
[[nodiscard]] constexpr T checked_midpoint(T first, T second) noexcept {
    using U = std::make_unsigned_t<T>;
    if (first <= second) {
        const U distance = static_cast<U>(static_cast<U>(second) - static_cast<U>(first));
        const T step = static_cast<T>(distance / U{2});
        return static_cast<T>(first + step);
    }
    const U distance = static_cast<U>(static_cast<U>(first) - static_cast<U>(second));
    const T step = static_cast<T>(distance / U{2});
    return static_cast<T>(first - step);
}

// Opposite infinities yield a quiet NaN. A single infinity or two
// identical infinities yield that infinity. NaN inputs propagate.
template<std::floating_point T>
[[nodiscard]] constexpr T checked_midpoint(T first, T second) noexcept {
    if (first != first)
        return first;
    if (second != second)
        return second;

    if constexpr (std::numeric_limits<T>::has_infinity) {
        constexpr T inf = std::numeric_limits<T>::infinity();
        const bool first_inf = first == inf || first == -inf;
        const bool second_inf = second == inf || second == -inf;
        if (first_inf && second_inf && first != second)
            return std::numeric_limits<T>::quiet_NaN();
        if (first_inf)
            return first;
        if (second_inf)
            return second;
    }

    constexpr T high = (std::numeric_limits<T>::max)() / T{2};
    constexpr T low = (std::numeric_limits<T>::min)() * T{2};
    const T a = first < T{0} ? -first : first;
    const T b = second < T{0} ? -second : second;
    if (a <= high && b <= high)
        return (first + second) / T{2};
    if (a < low)
        return first + second / T{2};
    if (b < low)
        return first / T{2} + second;
    return first / T{2} + second / T{2};
}

// Indices designate positions in the supplied span, including its one-past
// position. An empty span or an out-of-range index has no midpoint pointer.
template<class T, std::size_t Extent>
[[nodiscard]] constexpr std::optional<T*>
checked_midpoint(std::span<T, Extent> range, std::size_t first,
                 std::size_t second) noexcept {
    if (range.empty() || first > range.size() || second > range.size())
        return std::nullopt;
    return range.data() + checked_midpoint(first, second);
}

} // namespace cx

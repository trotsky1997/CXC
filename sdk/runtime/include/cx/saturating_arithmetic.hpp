// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <limits>
#include <type_traits>
#include <utility>

#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
#include <expected>
#else
#include "expected.hpp"
#endif

namespace cx {

enum class saturating_error : unsigned char {
    overflow,
    underflow,
    divide_by_zero,
};

template<class T>
concept saturating_integer =
    std::integral<T> &&
    std::same_as<T, std::remove_cv_t<T>> &&
    !std::same_as<T, bool> &&
    !std::same_as<T, char> &&
    !std::same_as<T, wchar_t> &&
    !std::same_as<T, char8_t> &&
    !std::same_as<T, char16_t> &&
    !std::same_as<T, char32_t>;

namespace detail::saturating {

enum class status : unsigned char {
    ok,
    overflow,
    underflow,
    divide_by_zero,
};

template<class T>
struct result {
    T value;
    status state;
};

template<class T>
constexpr std::expected<T, saturating_error> to_expected(result<T> r) noexcept {
    switch (r.state) {
    case status::ok:
        return r.value;
    case status::overflow:
        return std::unexpected(saturating_error::overflow);
    case status::underflow:
        return std::unexpected(saturating_error::underflow);
    case status::divide_by_zero:
        return std::unexpected(saturating_error::divide_by_zero);
    }
    return std::unexpected(saturating_error::divide_by_zero);
}

template<saturating_integer T>
constexpr result<T> add_impl(T x, T y) noexcept {
    constexpr T min_v = std::numeric_limits<T>::min();
    constexpr T max_v = std::numeric_limits<T>::max();

    if constexpr (std::unsigned_integral<T>) {
        if (x > static_cast<T>(max_v - y)) {
            return {max_v, status::overflow};
        }
        return {static_cast<T>(x + y), status::ok};
    } else {
        if (y > T{0}) {
            if (x > static_cast<T>(max_v - y)) {
                return {max_v, status::overflow};
            }
        } else if (y < T{0}) {
            if (x < static_cast<T>(min_v - y)) {
                return {min_v, status::underflow};
            }
        }
        return {static_cast<T>(x + y), status::ok};
    }
}

template<saturating_integer T>
constexpr result<T> sub_impl(T x, T y) noexcept {
    constexpr T min_v = std::numeric_limits<T>::min();
    constexpr T max_v = std::numeric_limits<T>::max();

    if constexpr (std::unsigned_integral<T>) {
        if (x < y) {
            return {T{0}, status::underflow};
        }
        return {static_cast<T>(x - y), status::ok};
    } else {
        if (y < T{0}) {
            if (x > static_cast<T>(max_v + y)) {
                return {max_v, status::overflow};
            }
        } else if (y > T{0}) {
            if (x < static_cast<T>(min_v + y)) {
                return {min_v, status::underflow};
            }
        }
        return {static_cast<T>(x - y), status::ok};
    }
}

template<saturating_integer T>
constexpr result<T> mul_impl(T x, T y) noexcept {
    constexpr T min_v = std::numeric_limits<T>::min();
    constexpr T max_v = std::numeric_limits<T>::max();

    if (x == T{0} || y == T{0}) {
        return {T{0}, status::ok};
    }

    if constexpr (std::unsigned_integral<T>) {
        if (x > static_cast<T>(max_v / y)) {
            return {max_v, status::overflow};
        }
        // Avoid signed int promotion overflow on targets where sizeof(T) < sizeof(int).
        using mul_u = std::conditional_t<(sizeof(T) < sizeof(unsigned int)), unsigned int, T>;
        return {static_cast<T>(static_cast<mul_u>(x) * static_cast<mul_u>(y)), status::ok};
    } else {
        if (x > T{0}) {
            if (y > T{0}) {
                if (x > static_cast<T>(max_v / y)) {
                    return {max_v, status::overflow};
                }
            } else {
                if (y < static_cast<T>(min_v / x)) {
                    return {min_v, status::underflow};
                }
            }
        } else {
            if (y > T{0}) {
                if (x < static_cast<T>(min_v / y)) {
                    return {min_v, status::underflow};
                }
            } else {
                if (x < static_cast<T>(max_v / y)) {
                    return {max_v, status::overflow};
                }
            }
        }
        return {static_cast<T>(x * y), status::ok};
    }
}

template<saturating_integer T>
constexpr result<T> div_impl(T x, T y) noexcept {
    constexpr T min_v = std::numeric_limits<T>::min();
    constexpr T max_v = std::numeric_limits<T>::max();

    if (y == T{0}) {
        if constexpr (std::unsigned_integral<T>) {
            return {x == T{0} ? T{0} : max_v, status::divide_by_zero};
        } else {
            return {x > T{0} ? max_v : (x < T{0} ? min_v : T{0}), status::divide_by_zero};
        }
    }

    if constexpr (std::signed_integral<T>) {
        if (x == min_v && y == T{-1}) {
            return {max_v, status::overflow};
        }
    }

    return {static_cast<T>(x / y), status::ok};
}

template<saturating_integer R, saturating_integer T>
constexpr result<R> cast_impl(T x) noexcept {
    constexpr R min_r = std::numeric_limits<R>::min();
    constexpr R max_r = std::numeric_limits<R>::max();

    if (std::cmp_less(x, min_r)) {
        return {min_r, status::underflow};
    }
    if (std::cmp_greater(x, max_r)) {
        return {max_r, status::overflow};
    }
    return {static_cast<R>(x), status::ok};
}

} // namespace detail::saturating

template<saturating_integer T>
constexpr T add_sat(T x, T y) noexcept {
    return detail::saturating::add_impl(x, y).value;
}

template<saturating_integer T>
constexpr T sub_sat(T x, T y) noexcept {
    return detail::saturating::sub_impl(x, y).value;
}

template<saturating_integer T>
constexpr T mul_sat(T x, T y) noexcept {
    return detail::saturating::mul_impl(x, y).value;
}

template<saturating_integer T>
constexpr T div_sat(T x, T y) noexcept {
    return detail::saturating::div_impl(x, y).value;
}

template<saturating_integer R, saturating_integer T>
constexpr R saturate_cast(T x) noexcept {
    return detail::saturating::cast_impl<R>(x).value;
}

template<saturating_integer T>
constexpr std::expected<T, saturating_error> checked_add(T x, T y) noexcept {
    return detail::saturating::to_expected(detail::saturating::add_impl(x, y));
}

template<saturating_integer T>
constexpr std::expected<T, saturating_error> checked_sub(T x, T y) noexcept {
    return detail::saturating::to_expected(detail::saturating::sub_impl(x, y));
}

template<saturating_integer T>
constexpr std::expected<T, saturating_error> checked_mul(T x, T y) noexcept {
    return detail::saturating::to_expected(detail::saturating::mul_impl(x, y));
}

template<saturating_integer T>
constexpr std::expected<T, saturating_error> checked_div(T x, T y) noexcept {
    return detail::saturating::to_expected(detail::saturating::div_impl(x, y));
}

template<saturating_integer R, saturating_integer T>
constexpr std::expected<R, saturating_error> checked_cast(T x) noexcept {
    return detail::saturating::to_expected(detail::saturating::cast_impl<R>(x));
}

} // namespace cx

#if !__STDC_HOSTED__ && __cplusplus > 202302L && \
    (!defined(__cpp_lib_saturation_arithmetic) || __cpp_lib_saturation_arithmetic < 202311L)
namespace std {
using ::cx::add_sat, ::cx::sub_sat, ::cx::mul_sat, ::cx::div_sat, ::cx::saturate_cast;
}
#endif

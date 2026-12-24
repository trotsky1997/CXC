// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <limits>
#include <type_traits>

namespace cx {
namespace stdckdint_detail {

template<class T>
struct is_integer : std::integral_constant<bool,
    std::is_integral<T>::value && !std::is_same<typename std::remove_cv<T>::type, bool>::value> {};

struct magnitude {
    std::uintmax_t value;
    bool negative;
};

template<class T>
constexpr magnitude unpack(T value) noexcept
{
    static_assert(is_integer<T>::value, "checked arithmetic requires integer operands");
    const bool negative = std::is_signed<T>::value && value < T(0);
    const std::uintmax_t bits = static_cast<std::uintmax_t>(value);
    return {negative ? std::uintmax_t(0) - bits : bits, negative};
}

template<class R>
constexpr bool store(R* result, std::uintmax_t value, bool negative, bool exceeded) noexcept
{
    static_assert(is_integer<R>::value && !std::is_const<R>::value,
                  "checked arithmetic requires a writable integer destination");
    static_assert(std::numeric_limits<R>::digits <= std::numeric_limits<std::uintmax_t>::digits,
                  "destination exceeds uintmax_t width");
    const std::uintmax_t limit = negative
        ? (std::is_signed<R>::value
            ? std::uintmax_t(0) - static_cast<std::uintmax_t>((std::numeric_limits<R>::min)())
            : std::uintmax_t(0))
        : static_cast<std::uintmax_t>((std::numeric_limits<R>::max)());
    const std::uintmax_t bits = negative ? std::uintmax_t(0) - value : value;
    *result = static_cast<R>(bits);
    return exceeded || value > limit;
}

constexpr magnitude sum(magnitude a, magnitude b, bool& exceeded) noexcept
{
    if (a.negative == b.negative) {
        const std::uintmax_t value = a.value + b.value;
        exceeded = value < a.value;
        return {value, a.negative};
    }
    if (a.value >= b.value)
        return {a.value - b.value, a.value != b.value && a.negative};
    return {b.value - a.value, b.negative};
}

}

template<class R, class A, class B>
constexpr bool checked_add(R* result, A a, B b) noexcept
{
    static_assert(stdckdint_detail::is_integer<R>::value &&
                  stdckdint_detail::is_integer<A>::value &&
                  stdckdint_detail::is_integer<B>::value, "integer types required");
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_add_overflow(a, b, result);
#else
    bool exceeded = false;
    const auto value = stdckdint_detail::sum(stdckdint_detail::unpack(a),
                                             stdckdint_detail::unpack(b), exceeded);
    return stdckdint_detail::store(result, value.value, value.negative, exceeded);
#endif
}

template<class R, class A, class B>
constexpr bool checked_sub(R* result, A a, B b) noexcept
{
    static_assert(stdckdint_detail::is_integer<R>::value &&
                  stdckdint_detail::is_integer<A>::value &&
                  stdckdint_detail::is_integer<B>::value, "integer types required");
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_sub_overflow(a, b, result);
#else
    bool exceeded = false;
    auto right = stdckdint_detail::unpack(b);
    if (right.value != 0) right.negative = !right.negative;
    const auto value = stdckdint_detail::sum(stdckdint_detail::unpack(a), right, exceeded);
    return stdckdint_detail::store(result, value.value, value.negative, exceeded);
#endif
}

template<class R, class A, class B>
constexpr bool checked_mul(R* result, A a, B b) noexcept
{
    static_assert(stdckdint_detail::is_integer<R>::value &&
                  stdckdint_detail::is_integer<A>::value &&
                  stdckdint_detail::is_integer<B>::value, "integer types required");
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_mul_overflow(a, b, result);
#else
    const auto left = stdckdint_detail::unpack(a);
    const auto right = stdckdint_detail::unpack(b);
    const bool exceeded = right.value != 0 &&
        left.value > (std::numeric_limits<std::uintmax_t>::max)() / right.value;
    const bool negative = left.value != 0 && right.value != 0 && left.negative != right.negative;
    return stdckdint_detail::store(result, left.value * right.value, negative, exceeded);
#endif
}

}

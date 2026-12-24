// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <functional>
#include <type_traits>
#include <utility>

#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
#include <expected>
#else
#include "expected.hpp"
#endif

namespace cx::detail::expected_value_or {

template<class>
inline constexpr bool is_expected = false;

template<class T, class E>
inline constexpr bool is_expected<std::expected<T, E>> = true;

template<class F, class A>
concept fallback_invocable = std::invocable<F, A> || std::invocable<F>;

// Prefer passing the active alternative when the callable accepts it.
template<class F, class A>
    requires fallback_invocable<F, A>
constexpr decltype(auto) invoke_fallback(F&& f, A&& arg) {
    if constexpr (std::invocable<F, A>)
        return std::invoke(std::forward<F>(f), std::forward<A>(arg));
    else
        return std::invoke(std::forward<F>(f));
}

template<class F, class A, class R>
concept fallback_constructs = fallback_invocable<F, A> &&
    requires(F&& f, A&& arg) {
        requires std::is_constructible_v<R, decltype(invoke_fallback(
            std::forward<F>(f), std::forward<A>(arg)))>;
    };

template<class Self, class F>
consteval bool can_value_or_else() {
    using X = std::remove_cvref_t<Self>;
    if constexpr (!is_expected<X> || std::is_volatile_v<std::remove_reference_t<Self>>) {
        return false;
    } else {
        using T = typename X::value_type;
        using A = decltype(std::declval<Self>().error());
        if constexpr (std::is_void_v<T>)
            return fallback_invocable<F, A>;
        else
            return std::is_constructible_v<T, decltype(*std::declval<Self>())> &&
                fallback_constructs<F, A, T>;
    }
}

template<class Self, class F>
consteval bool can_error_or_else() {
    using X = std::remove_cvref_t<Self>;
    if constexpr (!is_expected<X> || std::is_volatile_v<std::remove_reference_t<Self>>) {
        return false;
    } else {
        using T = typename X::value_type;
        using E = typename X::error_type;
        if constexpr (!std::is_constructible_v<E, decltype(std::declval<Self>().error())>)
            return false;
        else if constexpr (std::is_void_v<T>)
            return std::invocable<F> && std::is_constructible_v<E, std::invoke_result_t<F>>;
        else
            return fallback_constructs<F, decltype(*std::declval<Self>()), E>;
    }
}

} // namespace cx::detail::expected_value_or

namespace cx {

// Return the value, or lazily construct it from the fallback result.
// For expected<void, E>, the fallback is invoked for its side effects.
template<class Self, class F>
    requires (detail::expected_value_or::can_value_or_else<Self, F>())
constexpr auto value_or_else(Self&& self, F&& fallback)
    -> typename std::remove_cvref_t<Self>::value_type {
    using T = typename std::remove_cvref_t<Self>::value_type;
    if constexpr (std::is_void_v<T>) {
        if (!self)
            static_cast<void>(detail::expected_value_or::invoke_fallback(
                std::forward<F>(fallback), std::forward<Self>(self).error()));
    } else {
        if (self)
            return T(*std::forward<Self>(self));
        return T(detail::expected_value_or::invoke_fallback(
            std::forward<F>(fallback), std::forward<Self>(self).error()));
    }
}

// Return the error, or lazily construct it from the fallback result.
// For expected<void, E>, the fallback takes no arguments.
template<class Self, class F>
    requires (detail::expected_value_or::can_error_or_else<Self, F>())
constexpr auto error_or_else(Self&& self, F&& fallback)
    -> typename std::remove_cvref_t<Self>::error_type {
    using X = std::remove_cvref_t<Self>;
    using T = typename X::value_type;
    using E = typename X::error_type;
    if (!self)
        return E(std::forward<Self>(self).error());
    if constexpr (std::is_void_v<T>)
        return E(std::invoke(std::forward<F>(fallback)));
    else
        return E(detail::expected_value_or::invoke_fallback(
            std::forward<F>(fallback), *std::forward<Self>(self)));
}

} // namespace cx

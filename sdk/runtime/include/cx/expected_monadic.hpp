// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <functional>
#include <type_traits>
#include <utility>

#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
#include <expected>
#else
#include "expected.hpp"
#endif

namespace cx::detail::expected_monadic {

template<class>
inline constexpr bool is_expected_v = false;

template<class T, class E>
inline constexpr bool is_expected_v<std::expected<T, E>> = true;

template<class>
inline constexpr bool is_unexpected_v = false;

template<class E>
inline constexpr bool is_unexpected_v<std::unexpected<E>> = true;

template<class T>
concept expected_type = is_expected_v<std::remove_cvref_t<T>>;

template<class T>
concept valid_value_type = std::is_void_v<T> ||
    (std::is_object_v<T> && !std::is_array_v<T> && !is_unexpected_v<T> &&
     !std::same_as<T, std::in_place_t> && !std::same_as<T, std::unexpect_t> &&
     std::is_destructible_v<T>);

template<class E>
concept valid_error_type = std::is_object_v<E> && !std::is_array_v<E> &&
    !std::is_const_v<E> && !std::is_volatile_v<E> && !is_unexpected_v<E> &&
    std::is_destructible_v<E>;

template<class Self, bool IsVoid = std::is_void_v<typename std::remove_cvref_t<Self>::value_type>>
inline constexpr bool can_propagate_value_v = true;

template<class Self>
inline constexpr bool can_propagate_value_v<Self, false> =
    std::is_constructible_v<typename std::remove_cvref_t<Self>::value_type,
                            decltype(*std::declval<Self>())>;

template<class Op, class F>
struct pipe_closure {
    [[no_unique_address]] F fn;

    template<expected_type Self>
        requires std::invocable<const Op&, Self, F&>
    friend constexpr auto operator|(Self&& self, pipe_closure& closure) {
        return Op{}(std::forward<Self>(self), closure.fn);
    }

    template<expected_type Self>
        requires std::invocable<const Op&, Self, const F&>
    friend constexpr auto operator|(Self&& self, const pipe_closure& closure) {
        return Op{}(std::forward<Self>(self), closure.fn);
    }

    template<expected_type Self>
        requires std::invocable<const Op&, Self, F>
    friend constexpr auto operator|(Self&& self, pipe_closure&& closure) {
        return Op{}(std::forward<Self>(self), std::move(closure.fn));
    }

    template<expected_type Self>
        requires std::invocable<const Op&, Self, const F&&>
    friend constexpr auto operator|(Self&& self, const pipe_closure&& closure) {
        return Op{}(std::forward<Self>(self), std::move(closure.fn));
    }
};

struct and_then_fn {
    template<expected_type Self, class F>
        requires (std::is_void_v<typename std::remove_cvref_t<Self>::value_type> &&
                  std::invocable<F> &&
                  expected_type<std::invoke_result_t<F>> &&
                  std::same_as<typename std::remove_cvref_t<std::invoke_result_t<F>>::error_type,
                               typename std::remove_cvref_t<Self>::error_type> &&
                  std::constructible_from<typename std::remove_cvref_t<Self>::error_type,
                                          decltype(std::declval<Self>().error())>)
    constexpr auto operator()(Self&& self, F&& f) const {
        return std::forward<Self>(self).and_then(std::forward<F>(f));
    }

    template<expected_type Self, class F>
        requires (!std::is_void_v<typename std::remove_cvref_t<Self>::value_type> &&
                  std::invocable<F, decltype(*std::declval<Self>())> &&
                  expected_type<std::invoke_result_t<F, decltype(*std::declval<Self>())>> &&
                  std::same_as<typename std::remove_cvref_t<std::invoke_result_t<F, decltype(*std::declval<Self>())>>::error_type,
                               typename std::remove_cvref_t<Self>::error_type> &&
                  std::constructible_from<typename std::remove_cvref_t<Self>::error_type,
                                          decltype(std::declval<Self>().error())>)
    constexpr auto operator()(Self&& self, F&& f) const {
        return std::forward<Self>(self).and_then(std::forward<F>(f));
    }

    template<class F>
        requires std::constructible_from<std::decay_t<F>, F>
    constexpr auto operator()(F&& f) const {
        return pipe_closure<and_then_fn, std::decay_t<F>>{std::forward<F>(f)};
    }
};

struct transform_fn {
    template<expected_type Self, class F>
        requires (std::is_void_v<typename std::remove_cvref_t<Self>::value_type> &&
                  std::invocable<F> &&
                  valid_value_type<std::remove_cv_t<std::invoke_result_t<F>>> &&
                  std::constructible_from<typename std::remove_cvref_t<Self>::error_type,
                                          decltype(std::declval<Self>().error())>)
    constexpr auto operator()(Self&& self, F&& f) const {
        return std::forward<Self>(self).transform(std::forward<F>(f));
    }

    template<expected_type Self, class F>
        requires (!std::is_void_v<typename std::remove_cvref_t<Self>::value_type> &&
                  std::invocable<F, decltype(*std::declval<Self>())> &&
                  valid_value_type<std::remove_cv_t<std::invoke_result_t<F, decltype(*std::declval<Self>())>>> &&
                  std::constructible_from<typename std::remove_cvref_t<Self>::error_type,
                                          decltype(std::declval<Self>().error())>)
    constexpr auto operator()(Self&& self, F&& f) const {
        return std::forward<Self>(self).transform(std::forward<F>(f));
    }

    template<class F>
        requires std::constructible_from<std::decay_t<F>, F>
    constexpr auto operator()(F&& f) const {
        return pipe_closure<transform_fn, std::decay_t<F>>{std::forward<F>(f)};
    }
};

struct transform_error_fn {
    template<expected_type Self, class F>
        requires (std::invocable<F, decltype(std::declval<Self>().error())> &&
                  valid_error_type<std::remove_cv_t<std::invoke_result_t<F, decltype(std::declval<Self>().error())>>> &&
                  can_propagate_value_v<Self>)
    constexpr auto operator()(Self&& self, F&& f) const {
        return std::forward<Self>(self).transform_error(std::forward<F>(f));
    }

    template<class F>
        requires std::constructible_from<std::decay_t<F>, F>
    constexpr auto operator()(F&& f) const {
        return pipe_closure<transform_error_fn, std::decay_t<F>>{std::forward<F>(f)};
    }
};

struct or_else_fn {
    template<expected_type Self, class F>
        requires (std::invocable<F, decltype(std::declval<Self>().error())> &&
                  expected_type<std::invoke_result_t<F, decltype(std::declval<Self>().error())>> &&
                  std::same_as<typename std::remove_cvref_t<std::invoke_result_t<F, decltype(std::declval<Self>().error())>>::value_type,
                               typename std::remove_cvref_t<Self>::value_type> &&
                  can_propagate_value_v<Self>)
    constexpr auto operator()(Self&& self, F&& f) const {
        return std::forward<Self>(self).or_else(std::forward<F>(f));
    }

    template<class F>
        requires std::constructible_from<std::decay_t<F>, F>
    constexpr auto operator()(F&& f) const {
        return pipe_closure<or_else_fn, std::decay_t<F>>{std::forward<F>(f)};
    }
};

} // namespace cx::detail::expected_monadic

namespace cx {

inline constexpr detail::expected_monadic::and_then_fn and_then{};
inline constexpr detail::expected_monadic::transform_fn transform{};
inline constexpr detail::expected_monadic::transform_error_fn transform_error{};
inline constexpr detail::expected_monadic::or_else_fn or_else{};

} // namespace cx

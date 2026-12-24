// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <functional>
#include <iterator>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

namespace cx::detail::fold_right {

template<class F, class T, class I>
using result_t = std::decay_t<std::invoke_result_t<F&, std::iter_reference_t<I>, T>>;

template<class F, class T, class I>
concept foldable = std::bidirectional_iterator<I> && std::movable<T> &&
    std::copy_constructible<F> && std::invocable<F&, std::iter_reference_t<I>, T> &&
    std::convertible_to<T, result_t<F, T, I>> && std::movable<result_t<F, T, I>> &&
    std::invocable<F&, std::iter_reference_t<I>, result_t<F, T, I>> &&
    std::assignable_from<result_t<F, T, I>&,
        std::invoke_result_t<F&, std::iter_reference_t<I>, result_t<F, T, I>>>;

template<class F, class I>
concept last_foldable = std::bidirectional_iterator<I> &&
    std::constructible_from<std::iter_value_t<I>, std::iter_reference_t<I>> &&
    foldable<F, std::iter_value_t<I>, I>;

template<class I, class S, class T, class F>
    requires std::sentinel_for<S, I> && foldable<F, T, I>
constexpr auto apply(I first, S last, T init, F& f) -> result_t<F, T, I>
{
    using U = result_t<F, T, I>;
    if (first == last)
        return U(std::move(init));

    I tail = std::ranges::next(first, last);
    U value = std::invoke(f, *--tail, std::move(init));
    while (first != tail)
        value = std::invoke(f, *--tail, std::move(value));
    return value;
}

template<class I, class S, class F>
    requires std::sentinel_for<S, I> && last_foldable<F, I>
constexpr auto apply_last(I first, S last, F& f)
    -> std::optional<result_t<F, std::iter_value_t<I>, I>>
{
    using T = std::iter_value_t<I>;
    using U = result_t<F, T, I>;
    if (first == last)
        return std::nullopt;

    I tail = std::ranges::next(first, last);
    T init(*--tail);
    return std::optional<U>(std::in_place,
        apply(std::move(first), std::move(tail), std::move(init), f));
}

struct fold_right_fn {
    template<std::bidirectional_iterator I, std::sentinel_for<I> S, class T, class F>
        requires foldable<F, T, I>
    constexpr auto operator()(I first, S last, T init, F f) const -> result_t<F, T, I>
    {
        return apply(std::move(first), std::move(last), std::move(init), f);
    }

    template<std::ranges::bidirectional_range R, class T, class F>
        requires foldable<F, T, std::ranges::iterator_t<R>>
    constexpr auto operator()(R&& range, T init, F f) const
        -> result_t<F, T, std::ranges::iterator_t<R>>
    {
        auto first = std::ranges::begin(range);
        auto last = std::ranges::end(range);
        return apply(std::move(first), std::move(last), std::move(init), f);
    }
};

struct fold_right_last_fn {
    template<std::bidirectional_iterator I, std::sentinel_for<I> S, class F>
        requires last_foldable<F, I>
    constexpr auto operator()(I first, S last, F f) const
        -> std::optional<result_t<F, std::iter_value_t<I>, I>>
    {
        return apply_last(std::move(first), std::move(last), f);
    }

    template<std::ranges::bidirectional_range R, class F>
        requires last_foldable<F, std::ranges::iterator_t<R>>
    constexpr auto operator()(R&& range, F f) const
        -> std::optional<result_t<F, std::ranges::range_value_t<R>, std::ranges::iterator_t<R>>>
    {
        auto first = std::ranges::begin(range);
        auto last = std::ranges::end(range);
        return apply_last(std::move(first), std::move(last), f);
    }
};

}

namespace cx::ranges {
inline constexpr detail::fold_right::fold_right_fn fold_right{};
inline constexpr detail::fold_right::fold_right_last_fn fold_right_last{};
}

namespace cx {
using ranges::fold_right;
using ranges::fold_right_last;
}

#if !__STDC_HOSTED__ && __cplusplus > 202002L && \
    (!defined(__cpp_lib_ranges_fold) || __cpp_lib_ranges_fold < 202207L)
namespace std::ranges {
using ::cx::ranges::fold_right;
using ::cx::ranges::fold_right_last;
}
#endif

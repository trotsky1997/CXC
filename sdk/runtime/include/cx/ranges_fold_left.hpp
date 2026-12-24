// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <algorithm>
#include <concepts>
#include <functional>
#include <iterator>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

namespace cx::detail::fold_left {

template<class F, class T, class I>
using result_t = std::decay_t<std::invoke_result_t<F&, T, std::iter_reference_t<I>>>;

template<class F, class T, class I>
concept foldable = std::input_iterator<I> && std::invocable<F&, T, std::iter_reference_t<I>> &&
    std::convertible_to<T, result_t<F, T, I>> && std::movable<result_t<F, T, I>> &&
    std::invocable<F&, result_t<F, T, I>, std::iter_reference_t<I>> &&
    std::assignable_from<result_t<F, T, I>&,
        std::invoke_result_t<F&, result_t<F, T, I>, std::iter_reference_t<I>>>;

template<class I, class S, class T, class F>
    requires std::sentinel_for<S, I> && foldable<F, T, I>
constexpr auto apply(I& first, S& last, T init, F& f) -> result_t<F, T, I>
{
    using U = result_t<F, T, I>;
    if (first == last)
        return U(std::move(init));

    U value = std::invoke(f, std::move(init), *first);
    while (++first != last)
        value = std::invoke(f, std::move(value), *first);
    return value;
}

template<class F, class I>
concept first_foldable = std::input_iterator<I> &&
    std::constructible_from<std::iter_value_t<I>, std::iter_reference_t<I>> &&
    foldable<F, std::iter_value_t<I>, I>;

struct fold_left_fn {
    template<std::input_iterator I, std::sentinel_for<I> S, class T, class F>
        requires foldable<F, T, I>
    constexpr auto operator()(I first, S last, T init, F f) const -> result_t<F, T, I>
    {
        return apply(first, last, std::move(init), f);
    }

    template<std::ranges::input_range R, class T, class F>
        requires foldable<F, T, std::ranges::iterator_t<R>>
    constexpr auto operator()(R&& range, T init, F f) const
        -> result_t<F, T, std::ranges::iterator_t<R>>
    {
        auto first = std::ranges::begin(range);
        auto last = std::ranges::end(range);
        return apply(first, last, std::move(init), f);
    }
};

struct fold_left_first_fn {
    template<std::input_iterator I, std::sentinel_for<I> S, class F>
        requires first_foldable<F, I>
    constexpr auto operator()(I first, S last, F f) const
        -> std::optional<result_t<F, std::iter_value_t<I>, I>>
    {
        using T = std::iter_value_t<I>;
        using U = result_t<F, T, I>;
        if (first == last)
            return std::nullopt;
        T init(*first);
        ++first;
        return std::optional<U>(std::in_place, apply(first, last, std::move(init), f));
    }

    template<std::ranges::input_range R, class F>
        requires first_foldable<F, std::ranges::iterator_t<R>>
    constexpr auto operator()(R&& range, F f) const
        -> std::optional<result_t<F, std::ranges::range_value_t<R>, std::ranges::iterator_t<R>>>
    {
        using I = std::ranges::iterator_t<R>;
        using T = std::iter_value_t<I>;
        using U = result_t<F, T, I>;
        auto first = std::ranges::begin(range);
        auto last = std::ranges::end(range);
        if (first == last)
            return std::nullopt;
        T init(*first);
        ++first;
        return std::optional<U>(std::in_place, apply(first, last, std::move(init), f));
    }
};

}

namespace cx::ranges {
inline constexpr detail::fold_left::fold_left_fn fold_left{};
inline constexpr detail::fold_left::fold_left_first_fn fold_left_first{};
}

namespace cx {
using ranges::fold_left;
using ranges::fold_left_first;
}

// The native overlay supplies the C++23 fold subset when the bundled base
// headers do not already declare it. The cx entry points remain available
// independently of the hosted library's feature selection.
#if !__STDC_HOSTED__ && __cplusplus > 202002L && \
    (!defined(__cpp_lib_ranges_fold) || __cpp_lib_ranges_fold < 202207L)
namespace std::ranges {
inline constexpr ::cx::detail::fold_left::fold_left_fn fold_left{};
inline constexpr ::cx::detail::fold_left::fold_left_first_fn fold_left_first{};
}
#endif

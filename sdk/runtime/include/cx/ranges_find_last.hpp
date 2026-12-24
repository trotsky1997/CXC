// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <algorithm>
#include <concepts>
#include <functional>
#include <iterator>
#include <ranges>
#include <utility>

namespace cx::detail::find_last {

template<class I, class S, class Match>
    requires std::forward_iterator<I> && std::sentinel_for<S, I>
constexpr auto apply(I first, S last, Match& match) -> std::ranges::subrange<I>
{
    I found = first;
    bool matched = false;
    for (; first != last; ++first)
    {
        if (std::invoke(match, *first))
        {
            found = first;
            matched = true;
        }
    }
    if (!matched)
        found = first;
    return {found, first};
}

struct find_last_fn {
    template<std::forward_iterator I, std::sentinel_for<I> S, class T,
             class Proj = std::identity>
        requires std::indirect_binary_predicate<std::ranges::equal_to,
            std::projected<I, Proj>, const T*>
    constexpr auto operator()(I first, S last, const T& value, Proj proj = {}) const
        -> std::ranges::subrange<I>
    {
        auto match = [&](auto&& element) {
            return std::ranges::equal_to{}(
                std::invoke(proj, std::forward<decltype(element)>(element)), value);
        };
        return apply(std::move(first), std::move(last), match);
    }

    template<std::ranges::forward_range R, class T, class Proj = std::identity>
        requires std::indirect_binary_predicate<std::ranges::equal_to,
            std::projected<std::ranges::iterator_t<R>, Proj>, const T*>
    constexpr auto operator()(R&& range, const T& value, Proj proj = {}) const
        -> std::ranges::borrowed_subrange_t<R>
    {
        return (*this)(std::ranges::begin(range), std::ranges::end(range), value, std::move(proj));
    }
};

template<bool Negate>
struct find_last_pred_fn {
    template<std::forward_iterator I, std::sentinel_for<I> S, class Pred,
             class Proj = std::identity>
        requires std::indirect_unary_predicate<Pred, std::projected<I, Proj>>
    constexpr auto operator()(I first, S last, Pred pred, Proj proj = {}) const
        -> std::ranges::subrange<I>
    {
        auto match = [&](auto&& element) {
            if constexpr (Negate)
                return !std::invoke(pred, std::invoke(proj, std::forward<decltype(element)>(element)));
            else
                return bool(std::invoke(pred, std::invoke(proj, std::forward<decltype(element)>(element))));
        };
        return apply(std::move(first), std::move(last), match);
    }

    template<std::ranges::forward_range R, class Pred, class Proj = std::identity>
        requires std::indirect_unary_predicate<Pred,
            std::projected<std::ranges::iterator_t<R>, Proj>>
    constexpr auto operator()(R&& range, Pred pred, Proj proj = {}) const
        -> std::ranges::borrowed_subrange_t<R>
    {
        return (*this)(std::ranges::begin(range), std::ranges::end(range),
                       std::move(pred), std::move(proj));
    }
};

}

namespace cx::ranges {
inline constexpr detail::find_last::find_last_fn find_last{};
inline constexpr detail::find_last::find_last_pred_fn<false> find_last_if{};
inline constexpr detail::find_last::find_last_pred_fn<true> find_last_if_not{};
}

namespace cx {
using ranges::find_last;
using ranges::find_last_if;
using ranges::find_last_if_not;
}

#if !__STDC_HOSTED__ && __cplusplus > 202002L && \
    (!defined(__cpp_lib_ranges_find_last) || __cpp_lib_ranges_find_last < 202207L)
namespace std::ranges {
using ::cx::ranges::find_last;
using ::cx::ranges::find_last_if;
using ::cx::ranges::find_last_if_not;
}
#endif

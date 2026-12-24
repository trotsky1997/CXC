// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <functional>
#include <iterator>
#include <ranges>
#include <utility>

namespace cx::detail::starts_ends_with {

struct starts_with_fn {
    template<std::input_iterator I1, std::sentinel_for<I1> S1,
             std::input_iterator I2, std::sentinel_for<I2> S2,
             class Pred = std::ranges::equal_to, class Proj1 = std::identity, class Proj2 = std::identity>
        requires std::indirectly_comparable<I1, I2, Pred, Proj1, Proj2>
    constexpr bool operator()(I1 first, S1 last, I2 prefix, S2 prefix_last,
                              Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const
    {
        while (prefix != prefix_last) {
            if (first == last ||
                !std::invoke(pred, std::invoke(proj1, *first), std::invoke(proj2, *prefix)))
                return false;
            ++first;
            ++prefix;
        }
        return true;
    }

    template<std::ranges::input_range R1, std::ranges::input_range R2,
             class Pred = std::ranges::equal_to, class Proj1 = std::identity, class Proj2 = std::identity>
        requires std::indirectly_comparable<std::ranges::iterator_t<R1>,
            std::ranges::iterator_t<R2>, Pred, Proj1, Proj2>
    constexpr bool operator()(R1&& range, R2&& prefix, Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const
    {
        return (*this)(std::ranges::begin(range), std::ranges::end(range),
                       std::ranges::begin(prefix), std::ranges::end(prefix),
                       std::move(pred), std::move(proj1), std::move(proj2));
    }
};

template<class I, class S>
concept suffix_iterator = std::input_iterator<I> && std::sentinel_for<S, I> &&
    (std::forward_iterator<I> || std::sized_sentinel_for<S, I>);

template<class R>
concept suffix_range = std::ranges::input_range<R> &&
    (std::ranges::forward_range<R> || std::ranges::sized_range<R>);

template<class I, class S>
    requires suffix_iterator<I, S>
constexpr auto length(I& first, const S& last) -> std::iter_difference_t<I>
{
    if constexpr (std::sized_sentinel_for<S, I>)
        return last - first;
    else
        return std::ranges::distance(first, last);
}

struct ends_with_fn {
private:
    template<class I1, class S1, class I2, class S2, class D1, class D2,
             class Pred, class Proj1, class Proj2>
    static constexpr bool compare(I1 first, S1 last, I2 suffix, S2 suffix_last,
                                  D1 n1, D2 n2, Pred pred, Proj1 proj1, Proj2 proj2)
    {
        if (n1 < n2)
            return false;
        while (n1 > n2) {
            ++first;
            --n1;
        }
        return starts_with_fn{}(std::move(first), std::move(last),
                                std::move(suffix), std::move(suffix_last),
                                std::move(pred), std::move(proj1), std::move(proj2));
    }

public:
    template<class I1, class S1, class I2, class S2,
             class Pred = std::ranges::equal_to, class Proj1 = std::identity, class Proj2 = std::identity>
        requires suffix_iterator<I1, S1> && suffix_iterator<I2, S2> &&
            std::indirectly_comparable<I1, I2, Pred, Proj1, Proj2>
    constexpr bool operator()(I1 first, S1 last, I2 suffix, S2 suffix_last,
                              Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const
    {
        const auto n1 = length(first, last);
        const auto n2 = length(suffix, suffix_last);
        return compare(std::move(first), std::move(last), std::move(suffix), std::move(suffix_last),
                       n1, n2, std::move(pred), std::move(proj1), std::move(proj2));
    }

    template<suffix_range R1, suffix_range R2,
             class Pred = std::ranges::equal_to, class Proj1 = std::identity, class Proj2 = std::identity>
        requires std::indirectly_comparable<std::ranges::iterator_t<R1>,
            std::ranges::iterator_t<R2>, Pred, Proj1, Proj2>
    constexpr bool operator()(R1&& range, R2&& suffix, Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const
    {
        const auto n1 = std::ranges::distance(range);
        const auto n2 = std::ranges::distance(suffix);
        return compare(std::ranges::begin(range), std::ranges::end(range),
                       std::ranges::begin(suffix), std::ranges::end(suffix),
                       n1, n2, std::move(pred), std::move(proj1), std::move(proj2));
    }
};

}

namespace cx::ranges {
inline constexpr detail::starts_ends_with::starts_with_fn starts_with{};
inline constexpr detail::starts_ends_with::ends_with_fn ends_with{};
}

namespace cx {
using ranges::starts_with;
using ranges::ends_with;
}

#if !__STDC_HOSTED__ && __cplusplus > 202002L && \
    (!defined(__cpp_lib_ranges_starts_ends_with) || __cpp_lib_ranges_starts_ends_with < 202106L)
namespace std::ranges {
using ::cx::ranges::starts_with;
using ::cx::ranges::ends_with;
}
#endif

// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <functional>
#include <iterator>
#include <ranges>
#include <utility>

namespace cx::detail::contains {

struct contains_fn {
    template<std::input_iterator I, std::sentinel_for<I> S, class T, class Proj = std::identity>
        requires std::indirect_binary_predicate<std::ranges::equal_to,
            std::projected<I, Proj>, const T*>
    constexpr bool operator()(I first, S last, const T& value, Proj proj = {}) const
    {
        for (; first != last; ++first) {
            if (std::invoke(std::ranges::equal_to{}, std::invoke(proj, *first), value))
                return true;
        }
        return false;
    }

    template<std::ranges::input_range R, class T, class Proj = std::identity>
        requires std::indirect_binary_predicate<std::ranges::equal_to,
            std::projected<std::ranges::iterator_t<R>, Proj>, const T*>
    constexpr bool operator()(R&& range, const T& value, Proj proj = {}) const
    {
        return (*this)(std::ranges::begin(range), std::ranges::end(range), value, std::move(proj));
    }
};

struct contains_subrange_fn {
    template<std::forward_iterator I1, std::sentinel_for<I1> S1,
             std::forward_iterator I2, std::sentinel_for<I2> S2,
             class Pred = std::ranges::equal_to, class Proj1 = std::identity, class Proj2 = std::identity>
        requires std::indirectly_comparable<I1, I2, Pred, Proj1, Proj2>
    constexpr bool operator()(I1 first, S1 last, I2 needle, S2 needle_last,
                              Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const
    {
        if (needle == needle_last)
            return true;
        for (; first != last; ++first) {
            auto current = first;
            auto pattern = needle;
            while (current != last && pattern != needle_last &&
                   std::invoke(pred, std::invoke(proj1, *current), std::invoke(proj2, *pattern))) {
                ++current;
                ++pattern;
            }
            if (pattern == needle_last)
                return true;
            if (current == last)
                return false;
        }
        return false;
    }

    template<std::ranges::forward_range R1, std::ranges::forward_range R2,
             class Pred = std::ranges::equal_to, class Proj1 = std::identity, class Proj2 = std::identity>
        requires std::indirectly_comparable<std::ranges::iterator_t<R1>,
            std::ranges::iterator_t<R2>, Pred, Proj1, Proj2>
    constexpr bool operator()(R1&& range, R2&& needle, Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const
    {
        return (*this)(std::ranges::begin(range), std::ranges::end(range),
                       std::ranges::begin(needle), std::ranges::end(needle),
                       std::move(pred), std::move(proj1), std::move(proj2));
    }
};

}

namespace cx::ranges {
inline constexpr detail::contains::contains_fn contains{};
inline constexpr detail::contains::contains_subrange_fn contains_subrange{};
}

namespace cx {
using ranges::contains;
using ranges::contains_subrange;
}

#if !__STDC_HOSTED__ && __cplusplus > 202002L && \
    (!defined(__cpp_lib_ranges_contains) || __cpp_lib_ranges_contains < 202207L)
namespace std::ranges {
inline constexpr ::cx::detail::contains::contains_fn contains{};
inline constexpr ::cx::detail::contains::contains_subrange_fn contains_subrange{};
}
#endif

// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>
#include <variant>

namespace cx::ranges {

namespace detail::join_with {

template<bool Const, class T>
using maybe_const = std::conditional_t<Const, const T, T>;

template<class Outer, class Pattern>
concept compatible = std::ranges::forward_range<Outer> &&
    std::is_lvalue_reference_v<std::ranges::range_reference_t<Outer>> &&
    std::ranges::forward_range<std::ranges::range_reference_t<Outer>> &&
    std::ranges::forward_range<Pattern> &&
    requires {
        typename std::common_type_t<
            std::ranges::range_value_t<std::ranges::range_reference_t<Outer>>,
            std::ranges::range_value_t<Pattern>>;
        typename std::common_reference_t<
            std::ranges::range_reference_t<std::ranges::range_reference_t<Outer>>,
            std::ranges::range_reference_t<Pattern>>;
    } &&
    std::common_reference_with<
        std::common_reference_t<
            std::ranges::range_reference_t<std::ranges::range_reference_t<Outer>>,
            std::ranges::range_reference_t<Pattern>>&&,
        std::common_type_t<
            std::ranges::range_value_t<std::ranges::range_reference_t<Outer>>,
            std::ranges::range_value_t<Pattern>>&>;

template<class T>
concept scalar = !std::ranges::range<T> &&
    std::constructible_from<std::decay_t<T>, T> &&
    std::move_constructible<std::decay_t<T>>;

template<class T>
    requires (std::ranges::viewable_range<T> || scalar<T>)
constexpr auto make_pattern(T&& value)
{
    if constexpr (std::ranges::viewable_range<T>)
        return std::views::all(std::forward<T>(value));
    else
        return std::ranges::single_view<std::decay_t<T>>(std::forward<T>(value));
}

template<class T>
using pattern_t = decltype(make_pattern(std::declval<T>()));

} // namespace detail::join_with

// Iterators refer to the view and its stored bases. The view must remain alive
// and its underlying ranges must not be invalidated during iteration.
template<std::ranges::view Outer, std::ranges::view Pattern>
    requires detail::join_with::compatible<Outer, Pattern>
class join_with_view : public std::ranges::view_interface<join_with_view<Outer, Pattern>>
{
    Outer outer_;
    [[no_unique_address]] Pattern pattern_;

    template<bool Const>
    class iterator
    {
        using parent_type = detail::join_with::maybe_const<Const, join_with_view>;
        using outer_type = detail::join_with::maybe_const<Const, Outer>;
        using pattern_type = detail::join_with::maybe_const<Const, Pattern>;
        using inner_type = std::ranges::range_reference_t<outer_type>;
        using outer_iterator = std::ranges::iterator_t<outer_type>;
        using inner_iterator = std::ranges::iterator_t<inner_type>;
        using pattern_iterator = std::ranges::iterator_t<pattern_type>;
        using position_type = std::variant<std::monostate, inner_iterator, pattern_iterator>;
        using reference = std::common_reference_t<
            std::ranges::range_reference_t<inner_type>,
            std::ranges::range_reference_t<pattern_type>>;

        parent_type* parent_ = nullptr;
        outer_iterator outer_it_{};
        position_type position_{};

        constexpr void enter_inner()
        {
            position_.template emplace<1>(std::ranges::begin(*outer_it_));
        }

        // Skip exhausted inner ranges. A delimiter belongs to each boundary,
        // even when either neighboring inner range is empty. During a delimiter
        // traversal outer_it_ already denotes the next inner range.
        constexpr void satisfy()
        {
            while (position_.index() == 1 &&
                   std::get<1>(position_) == std::ranges::end(*outer_it_)) {
                ++outer_it_;
                if (outer_it_ == std::ranges::end(parent_->outer_)) {
                    position_.template emplace<0>();
                    return;
                }
                auto first = std::ranges::begin(parent_->pattern_);
                if (first != std::ranges::end(parent_->pattern_)) {
                    position_.template emplace<2>(std::move(first));
                    return;
                }
                enter_inner();
            }
        }

        friend class join_with_view;
        constexpr explicit iterator(parent_type* parent)
            : parent_(parent), outer_it_(std::ranges::begin(parent->outer_))
        {
            if (outer_it_ != std::ranges::end(parent_->outer_)) {
                enter_inner();
                satisfy();
            }
        }

    public:
        using iterator_concept = std::forward_iterator_tag;
        using iterator_category = std::input_iterator_tag;
        using value_type = std::common_type_t<
            std::ranges::range_value_t<inner_type>,
            std::ranges::range_value_t<pattern_type>>;
        using difference_type = std::common_type_t<
            std::ranges::range_difference_t<outer_type>,
            std::ranges::range_difference_t<inner_type>,
            std::ranges::range_difference_t<pattern_type>>;

        constexpr iterator() = default;

        constexpr reference operator*() const
        {
            if (position_.index() == 1)
                return static_cast<reference>(*std::get<1>(position_));
            return static_cast<reference>(*std::get<2>(position_));
        }

        constexpr iterator& operator++()
        {
            if (position_.index() == 1) {
                ++std::get<1>(position_);
            } else {
                auto& it = std::get<2>(position_);
                ++it;
                if (it == std::ranges::end(parent_->pattern_))
                    enter_inner();
            }
            satisfy();
            return *this;
        }

        constexpr iterator operator++(int)
        {
            auto old = *this;
            ++*this;
            return old;
        }

        friend constexpr bool operator==(const iterator& a, const iterator& b)
        {
            return a.parent_ == b.parent_ && a.outer_it_ == b.outer_it_ &&
                   a.position_ == b.position_;
        }

        friend constexpr bool operator==(const iterator& it, std::default_sentinel_t) noexcept
        {
            return it.position_.index() == 0;
        }
    };

public:
    constexpr join_with_view()
        requires std::default_initializable<Outer> && std::default_initializable<Pattern>
        = default;

    constexpr explicit join_with_view(Outer outer, Pattern pattern)
        : outer_(std::move(outer)), pattern_(std::move(pattern)) {}

    template<std::ranges::viewable_range R, class P>
        requires std::same_as<std::views::all_t<R>, Outer> &&
            std::same_as<detail::join_with::pattern_t<P>, Pattern>
    constexpr join_with_view(R&& outer, P&& pattern)
        : join_with_view(std::views::all(std::forward<R>(outer)),
                         detail::join_with::make_pattern(std::forward<P>(pattern))) {}

    constexpr auto begin() { return iterator<false>(this); }

    constexpr auto begin() const
        requires detail::join_with::compatible<const Outer, const Pattern>
    {
        return iterator<true>(this);
    }

    constexpr std::default_sentinel_t end() const noexcept { return {}; }
};

template<class R, class P>
    requires std::ranges::viewable_range<R> &&
        requires { typename detail::join_with::pattern_t<P>; }
join_with_view(R&&, P&&) -> join_with_view<
    std::views::all_t<R>, detail::join_with::pattern_t<P>>;

} // namespace cx::ranges

namespace cx::views {

namespace detail::join_with {

template<class Bound>
struct closure
{
    [[no_unique_address]] Bound pattern;
    using Pattern = ::cx::ranges::detail::join_with::pattern_t<Bound>;

    template<std::ranges::viewable_range R>
        requires std::copy_constructible<Bound> &&
            ::cx::ranges::detail::join_with::compatible<std::views::all_t<R>, Pattern>
    constexpr auto operator()(R&& outer) const&
    {
        return ::cx::ranges::join_with_view<std::views::all_t<R>, Pattern>(
            std::views::all(std::forward<R>(outer)),
            ::cx::ranges::detail::join_with::make_pattern(Bound(pattern)));
    }

    template<std::ranges::viewable_range R>
        requires ::cx::ranges::detail::join_with::compatible<std::views::all_t<R>, Pattern>
    constexpr auto operator()(R&& outer) &&
    {
        return ::cx::ranges::join_with_view<std::views::all_t<R>, Pattern>(
            std::views::all(std::forward<R>(outer)),
            ::cx::ranges::detail::join_with::make_pattern(std::move(pattern)));
    }

    template<std::ranges::viewable_range R>
        requires std::copy_constructible<Bound> &&
            ::cx::ranges::detail::join_with::compatible<std::views::all_t<R>, Pattern>
    friend constexpr auto operator|(R&& outer, const closure& self)
    {
        return self(std::forward<R>(outer));
    }

    template<std::ranges::viewable_range R>
        requires ::cx::ranges::detail::join_with::compatible<std::views::all_t<R>, Pattern>
    friend constexpr auto operator|(R&& outer, closure&& self)
    {
        return std::move(self)(std::forward<R>(outer));
    }
};

} // namespace detail::join_with

struct join_with_fn
{
    template<std::ranges::viewable_range R, class P>
        requires requires { typename ::cx::ranges::detail::join_with::pattern_t<P>; } &&
            ::cx::ranges::detail::join_with::compatible<
                std::views::all_t<R>, ::cx::ranges::detail::join_with::pattern_t<P>>
    constexpr auto operator()(R&& outer, P&& pattern) const
    {
        using pattern_type = ::cx::ranges::detail::join_with::pattern_t<P>;
        return ::cx::ranges::join_with_view<std::views::all_t<R>, pattern_type>(
            std::views::all(std::forward<R>(outer)),
            ::cx::ranges::detail::join_with::make_pattern(std::forward<P>(pattern)));
    }

    template<class P>
        requires requires { typename ::cx::ranges::detail::join_with::pattern_t<P>; }
    constexpr auto operator()(P&& pattern) const
    {
        if constexpr (std::ranges::viewable_range<P> && !std::is_lvalue_reference_v<P> &&
                      !std::ranges::view<std::decay_t<P>>) {
            using bound_type = std::decay_t<P>;
            return detail::join_with::closure<bound_type>{std::forward<P>(pattern)};
        } else {
            using pattern_type = ::cx::ranges::detail::join_with::pattern_t<P>;
            return detail::join_with::closure<pattern_type>{
                ::cx::ranges::detail::join_with::make_pattern(std::forward<P>(pattern))};
        }
    }
};

inline constexpr join_with_fn join_with{};

} // namespace cx::views

#if __cplusplus > 202002L && (!defined(__cpp_lib_ranges_join_with) || __cpp_lib_ranges_join_with < 202202L)
namespace std::ranges {
using ::cx::ranges::join_with_view;
namespace views {
using ::cx::views::join_with;
}
}
#endif

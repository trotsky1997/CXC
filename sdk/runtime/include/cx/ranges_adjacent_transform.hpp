// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>

#if __cplusplus > 202002L && (!defined(__cpp_lib_ranges_zip) || __cpp_lib_ranges_zip < 202110L)
namespace cx::detail::adjacent_transform {
template<class F, class R>
concept compatible = std::ranges::forward_range<R> &&
    std::invocable<F, std::ranges::range_reference_t<R>, std::ranges::range_reference_t<R>> &&
    std::is_object_v<std::remove_cvref_t<std::invoke_result_t<F,
        std::ranges::range_reference_t<R>, std::ranges::range_reference_t<R>>>>;
}

namespace std::ranges {
// Two-element specialization of the adjacent transform view.
template<forward_range V, copy_constructible F, size_t N>
    requires view<V> && (N == 2) && is_object_v<F> &&
        ::cx::detail::adjacent_transform::compatible<F&, V>
class adjacent_transform_view : public view_interface<adjacent_transform_view<V, F, N>>
{
    V base_;
    [[no_unique_address]] F fun_;

    template<bool Const>
    using base_type = conditional_t<Const, const V, V>;

    template<bool Const>
    class iterator
    {
        using B = base_type<Const>;
        using I = iterator_t<B>;
        using S = sentinel_t<B>;
        using Parent = conditional_t<Const, const adjacent_transform_view, adjacent_transform_view>;
        I first_{};
        I second_{};
        S end_{};
        Parent* parent_ = nullptr;

        template<bool> friend class iterator;

    public:
        using iterator_concept = forward_iterator_tag;
        using iterator_category = input_iterator_tag;
        using difference_type = range_difference_t<B>;
        using value_type = remove_cvref_t<invoke_result_t<
            conditional_t<Const, const F&, F&>, range_reference_t<B>, range_reference_t<B>>>;

        constexpr iterator() = default;
        constexpr iterator(Parent* parent, I first, S end)
            : first_(first), second_(std::move(first)), end_(std::move(end)), parent_(parent)
        {
            if (second_ != end_)
                ++second_;
        }

        template<bool Other>
            requires Const && (!Other) && convertible_to<iterator_t<V>, I> &&
                convertible_to<sentinel_t<V>, S>
        constexpr iterator(iterator<Other> other)
            : first_(std::move(other.first_)), second_(std::move(other.second_)),
              end_(std::move(other.end_)), parent_(other.parent_) {}

        constexpr decltype(auto) operator*() const
        {
            return std::invoke(parent_->fun_, *first_, *second_);
        }

        constexpr iterator& operator++()
        {
            ++first_;
            ++second_;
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
            return a.second_ == b.second_;
        }

        friend constexpr bool operator==(const iterator& it, default_sentinel_t)
        {
            return it.second_ == it.end_;
        }
    };

public:
    constexpr adjacent_transform_view() requires default_initializable<V> && default_initializable<F> = default;

    constexpr explicit adjacent_transform_view(V base, F fun)
        : base_(std::move(base)), fun_(std::move(fun)) {}

    constexpr V base() const& requires copy_constructible<V> { return base_; }
    constexpr V base() && { return std::move(base_); }

    constexpr auto begin()
    {
        return iterator<false>(this, ranges::begin(base_), ranges::end(base_));
    }

    constexpr auto begin() const
        requires ::cx::detail::adjacent_transform::compatible<const F&, const V>
    {
        return iterator<true>(this, ranges::begin(base_), ranges::end(base_));
    }

    constexpr default_sentinel_t end() const noexcept { return {}; }

    constexpr auto size() requires sized_range<V>
    {
        auto n = ranges::size(base_);
        using U = decltype(n);
        return n < U(2) ? U(0) : U(n - U(1));
    }

    constexpr auto size() const requires sized_range<const V>
    {
        auto n = ranges::size(base_);
        using U = decltype(n);
        return n < U(2) ? U(0) : U(n - U(1));
    }
};

template<class R, class F>
adjacent_transform_view(R&&, F) -> adjacent_transform_view<views::all_t<R>, F, 2>;

namespace views {
namespace __cx_adjacent_transform {
template<class F>
struct closure : range_adaptor_closure<closure<F>>
{
    [[no_unique_address]] F fun;

    constexpr explicit closure(F f) : fun(std::move(f)) {}

    template<viewable_range R>
        requires ::cx::detail::adjacent_transform::compatible<F&, all_t<R>>
    constexpr auto operator()(R&& r) const&
    {
        return adjacent_transform_view<all_t<R>, F, 2>(all(std::forward<R>(r)), fun);
    }

    template<viewable_range R>
        requires ::cx::detail::adjacent_transform::compatible<F&, all_t<R>>
    constexpr auto operator()(R&& r) &&
    {
        return adjacent_transform_view<all_t<R>, F, 2>(all(std::forward<R>(r)), std::move(fun));
    }
};

template<size_t N>
struct fn
{
    template<viewable_range R, class F>
        requires (N == 2) && copy_constructible<decay_t<F>> &&
            ::cx::detail::adjacent_transform::compatible<decay_t<F>&, all_t<R>>
    constexpr auto operator()(R&& r, F&& f) const
    {
        return adjacent_transform_view<all_t<R>, decay_t<F>, N>(
            all(std::forward<R>(r)), std::forward<F>(f));
    }

    template<class F> requires (N == 2) && copy_constructible<decay_t<F>>
    constexpr auto operator()(F&& f) const
    {
        return closure<decay_t<F>>(std::forward<F>(f));
    }
};
}

template<size_t N>
inline constexpr __cx_adjacent_transform::fn<N> adjacent_transform{};
inline constexpr auto pairwise_transform = adjacent_transform<2>;
}
}
#endif

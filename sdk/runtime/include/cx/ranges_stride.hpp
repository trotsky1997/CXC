// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>

#if __cplusplus > 202002L && (!defined(__cpp_lib_ranges_stride) || __cpp_lib_ranges_stride < 202207L)

namespace cx::detail::stride {
[[noreturn]] inline void invalid_stride() noexcept
{
    __builtin_trap();
}

template<class T>
concept stride_integer = std::integral<T>
    && !std::same_as<T, bool>
    && !std::same_as<T, char>
    && !std::same_as<T, wchar_t>
    && !std::same_as<T, char8_t>
    && !std::same_as<T, char16_t>
    && !std::same_as<T, char32_t>;

template<class To, class From>
constexpr To stride_step(From n)
{
    if (n <= 0)
        invalid_stride();
    if constexpr (std::integral<To>)
    {
        if (!std::in_range<To>(n))
            invalid_stride();
    }
    return static_cast<To>(n);
}

template<class U, class D>
constexpr U strided_size(U n, D step)
{
    if (n == 0)
        return U(0);
    if constexpr (std::integral<U> && std::integral<D>)
    {
        if (std::cmp_greater_equal(step, n))
            return U(1);
    }
    const auto s = static_cast<U>(step);
    return static_cast<U>((n - U(1)) / s + U(1));
}

template<class B, bool IsForward>
struct iter_cat {};

template<class B>
    requires requires { typename std::iterator_traits<std::ranges::iterator_t<B>>::iterator_category; }
struct iter_cat<B, true>
{
    using base_cat = typename std::iterator_traits<std::ranges::iterator_t<B>>::iterator_category;
    using iterator_category = std::conditional_t<
        std::derived_from<base_cat, std::forward_iterator_tag>,
        std::forward_iterator_tag,
        base_cat>;
};
}

namespace std::ranges {
// Freestanding subset: input and forward iteration, sentinel termination,
// and size when the base is sized. Bidirectional/random-access operations
// are not provided.
template<input_range V> requires view<V>
class stride_view : public view_interface<stride_view<V>>
{
    V base_;
    range_difference_t<V> stride_;

    template<bool Const>
    using base_type = conditional_t<Const, const V, V>;

    template<bool Const>
    class iterator : public ::cx::detail::stride::iter_cat<base_type<Const>, forward_range<base_type<Const>>>
    {
        using B = base_type<Const>;
        using I = iterator_t<B>;
        using S = sentinel_t<B>;
        using D = range_difference_t<B>;

        I current_{};
        S end_{};
        D stride_{};

        friend class iterator<!Const>;

    public:
        using iterator_concept = conditional_t<
            forward_range<B>,
            forward_iterator_tag,
            input_iterator_tag>;
        using value_type = range_value_t<B>;
        using difference_type = D;

        constexpr iterator() requires default_initializable<I> = default;

        constexpr iterator(I current, S end, D stride)
            : current_(std::move(current))
            , end_(std::move(end))
            , stride_(stride)
        {}

        constexpr iterator(iterator<!Const> other)
            requires Const
                && convertible_to<iterator_t<V>, I>
                && convertible_to<sentinel_t<V>, S>
            : current_(std::move(other.current_))
            , end_(std::move(other.end_))
            , stride_(static_cast<D>(other.stride_))
        {}

        constexpr const I& base() const& noexcept { return current_; }
        constexpr I base() && { return std::move(current_); }

        constexpr decltype(auto) operator*() const { return *current_; }

        constexpr iterator& operator++()
        {
            ranges::advance(current_, stride_, end_);
            return *this;
        }

        constexpr void operator++(int)
            requires (!forward_range<B>)
        {
            ++*this;
        }

        constexpr iterator operator++(int)
            requires forward_range<B>
        {
            auto old = *this;
            ++*this;
            return old;
        }

        friend constexpr bool operator==(const iterator& a, const iterator& b)
            requires forward_range<B>
        {
            return a.current_ == b.current_;
        }

        friend constexpr bool operator==(const iterator& it, default_sentinel_t)
        {
            return it.current_ == it.end_;
        }

        friend constexpr range_rvalue_reference_t<B> iter_move(const iterator& it)
            noexcept(noexcept(ranges::iter_move(it.current_)))
        {
            return ranges::iter_move(it.current_);
        }

        friend constexpr void iter_swap(const iterator& a, const iterator& b)
            noexcept(noexcept(ranges::iter_swap(a.current_, b.current_)))
            requires indirectly_swappable<I>
        {
            ranges::iter_swap(a.current_, b.current_);
        }
    };

public:
    constexpr stride_view() requires default_initializable<V> : base_(), stride_(1) {}

    constexpr explicit stride_view(V base, range_difference_t<V> stride)
        : base_(std::move(base))
        , stride_(stride)
    {
        if (stride_ <= 0)
            ::cx::detail::stride::invalid_stride();
    }

    constexpr V base() const& requires copy_constructible<V> { return base_; }
    constexpr V base() && { return std::move(base_); }
    constexpr range_difference_t<V> stride() const noexcept { return stride_; }

    constexpr auto begin()
    {
        return iterator<false>(ranges::begin(base_), ranges::end(base_), stride_);
    }
    constexpr auto begin() const requires input_range<const V>
    {
        using D = range_difference_t<const V>;
        return iterator<true>(ranges::begin(base_), ranges::end(base_), static_cast<D>(stride_));
    }

    constexpr auto end()
    {
        if constexpr (common_range<V> && sized_range<V> && forward_range<V>)
            return iterator<false>(ranges::end(base_), ranges::end(base_), stride_);
        else
            return default_sentinel;
    }
    constexpr auto end() const requires input_range<const V>
    {
        if constexpr (common_range<const V> && sized_range<const V> && forward_range<const V>)
        {
            using D = range_difference_t<const V>;
            return iterator<true>(ranges::end(base_), ranges::end(base_), static_cast<D>(stride_));
        }
        else
            return default_sentinel;
    }

    constexpr auto size() requires sized_range<V>
    {
        return ::cx::detail::stride::strided_size(ranges::size(base_), stride_);
    }
    constexpr auto size() const requires sized_range<const V>
    {
        return ::cx::detail::stride::strided_size(ranges::size(base_), stride_);
    }
};

template<class R>
stride_view(R&&, range_difference_t<R>) -> stride_view<views::all_t<R>>;

template<class V>
inline constexpr bool enable_borrowed_range<stride_view<V>> = enable_borrowed_range<V>;

namespace views {
namespace __cx_stride {
template<class N>
struct closure : range_adaptor_closure<closure<N>>
{
    N count;

    constexpr explicit closure(N n) : count(n)
    {
        if (n <= 0)
            ::cx::detail::stride::invalid_stride();
    }

    template<viewable_range R> requires input_range<R>
    constexpr auto operator()(R&& r) const
    {
        using D = range_difference_t<R>;
        return stride_view<all_t<R>>(all(std::forward<R>(r)),
            ::cx::detail::stride::stride_step<D>(count));
    }
};

struct fn
{
    template<viewable_range R, ::cx::detail::stride::stride_integer N>
        requires input_range<R>
    constexpr auto operator()(R&& r, N n) const
    {
        return closure<N>(n)(std::forward<R>(r));
    }

    template<::cx::detail::stride::stride_integer N>
    constexpr auto operator()(N n) const
    {
        return closure<N>(n);
    }
};
}
inline constexpr __cx_stride::fn stride{};
}
}
#endif

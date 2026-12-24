// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>

#if __cplusplus > 202002L && (!defined(__cpp_lib_ranges_chunk) || __cpp_lib_ranges_chunk < 202202L)

namespace cx::detail::chunk {
[[noreturn]] inline void invalid_chunk() noexcept
{
    __builtin_trap();
}

template<class T>
concept chunk_integer = std::integral<T>
    && !std::same_as<T, bool>
    && !std::same_as<T, char>
    && !std::same_as<T, wchar_t>
    && !std::same_as<T, char8_t>
    && !std::same_as<T, char16_t>
    && !std::same_as<T, char32_t>;

template<class To, class From>
constexpr To chunk_size(From n)
{
    if constexpr (std::is_signed_v<From>)
    {
        if (n <= 0)
            invalid_chunk();
    }
    else
    {
        if (n == 0)
            invalid_chunk();
    }
    if constexpr (std::integral<To>)
    {
        if (!std::in_range<To>(n))
            invalid_chunk();
    }
    return static_cast<To>(n);
}

template<class U, class D>
constexpr U chunk_count(U n, D step)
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
}

namespace std::ranges {
template<forward_range V> requires view<V>
class chunk_view : public view_interface<chunk_view<V>>
{
    V base_;
    range_difference_t<V> n_;

    template<bool Const>
    using base_type = conditional_t<Const, const V, V>;

    template<bool Const>
    class iterator
    {
        using B = base_type<Const>;
        using I = iterator_t<B>;
        using S = sentinel_t<B>;
        using D = range_difference_t<B>;

        I current_{};
        S end_{};
        D n_{};

        friend class iterator<!Const>;

    public:
        using iterator_category = input_iterator_tag;
        using iterator_concept = forward_iterator_tag;
        using value_type = decltype(views::take(
            subrange(std::declval<I>(), std::declval<S>()),
            std::declval<D>()));
        using difference_type = D;

        constexpr iterator() = default;

        constexpr iterator(I current, S end, D n)
            : current_(std::move(current))
            , end_(std::move(end))
            , n_(n)
        {}

        constexpr iterator(iterator<!Const> other)
            requires Const
                && convertible_to<iterator_t<V>, I>
                && convertible_to<sentinel_t<V>, S>
            : current_(std::move(other.current_))
            , end_(std::move(other.end_))
            , n_(static_cast<D>(other.n_))
        {}

        constexpr value_type operator*() const
        {
            return views::take(subrange(current_, end_), n_);
        }

        constexpr iterator& operator++()
        {
            ranges::advance(current_, n_, end_);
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
            return a.current_ == b.current_;
        }

        friend constexpr bool operator==(const iterator& it, default_sentinel_t)
        {
            return it.current_ == it.end_;
        }
    };

public:
    constexpr chunk_view() requires default_initializable<V> : base_(), n_(1) {}

    constexpr explicit chunk_view(V base, range_difference_t<V> n)
        : base_(std::move(base))
        , n_(n)
    {
        if (n_ <= 0)
            ::cx::detail::chunk::invalid_chunk();
    }

    constexpr V base() const& requires copy_constructible<V> { return base_; }
    constexpr V base() && { return std::move(base_); }

    constexpr auto begin()
    {
        return iterator<false>(ranges::begin(base_), ranges::end(base_), n_);
    }

    constexpr auto begin() const requires forward_range<const V>
    {
        using D = range_difference_t<const V>;
        return iterator<true>(ranges::begin(base_), ranges::end(base_), static_cast<D>(n_));
    }

    constexpr auto end()
    {
        if constexpr (common_range<V>)
            return iterator<false>(ranges::end(base_), ranges::end(base_), n_);
        else
            return default_sentinel;
    }

    constexpr auto end() const requires forward_range<const V>
    {
        if constexpr (common_range<const V>)
        {
            using D = range_difference_t<const V>;
            return iterator<true>(ranges::end(base_), ranges::end(base_), static_cast<D>(n_));
        }
        else
        {
            return default_sentinel;
        }
    }

    constexpr auto size() requires sized_range<V>
    {
        return ::cx::detail::chunk::chunk_count(ranges::size(base_), n_);
    }

    constexpr auto size() const requires sized_range<const V>
    {
        using D = range_difference_t<const V>;
        return ::cx::detail::chunk::chunk_count(ranges::size(base_), static_cast<D>(n_));
    }
};

template<class R>
chunk_view(R&&, range_difference_t<R>) -> chunk_view<views::all_t<R>>;

namespace views {
namespace __cx_chunk {
template<class N>
struct closure : range_adaptor_closure<closure<N>>
{
    N count;

    constexpr explicit closure(N n) : count(n)
    {
        if constexpr (std::is_signed_v<N>)
        {
            if (n <= 0)
                ::cx::detail::chunk::invalid_chunk();
        }
        else
        {
            if (n == 0)
                ::cx::detail::chunk::invalid_chunk();
        }
    }

    template<viewable_range R> requires forward_range<R>
    constexpr auto operator()(R&& r) const
    {
        using D = range_difference_t<R>;
        return chunk_view<all_t<R>>(all(std::forward<R>(r)),
            ::cx::detail::chunk::chunk_size<D>(count));
    }
};

struct fn
{
    template<viewable_range R, ::cx::detail::chunk::chunk_integer N>
        requires forward_range<R>
    constexpr auto operator()(R&& r, N n) const
    {
        return closure<N>(n)(std::forward<R>(r));
    }

    template<::cx::detail::chunk::chunk_integer N>
    constexpr auto operator()(N n) const
    {
        return closure<N>(n);
    }
};
}
inline constexpr __cx_chunk::fn chunk{};
}
}
#endif

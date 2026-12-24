// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>

#if __cplusplus > 202002L && (!defined(__cpp_lib_ranges_slide) || __cpp_lib_ranges_slide < 202202L)

namespace cx::detail::slide {
[[noreturn]] inline void invalid_window() noexcept
{
    __builtin_trap();
}

template<class To, class From>
constexpr To window_size(From n)
{
    if (n <= 0 || !std::in_range<To>(n))
        invalid_window();
    return static_cast<To>(n);
}
}

namespace std::ranges {
template<forward_range V> requires view<V>
class slide_view : public view_interface<slide_view<V>>
{
    V base_;
    range_difference_t<V> count_;

    template<bool Const>
    using base_type = conditional_t<Const, const V, V>;

    template<bool Const>
    class iterator
    {
        using B = base_type<Const>;
        using I = iterator_t<B>;
        using S = sentinel_t<B>;
        using D = range_difference_t<B>;
        I first_{};
        I last_{};
        S end_{};
        D count_{};

    public:
        using iterator_concept = forward_iterator_tag;
        using difference_type = D;
        using value_type = decltype(views::counted(declval<I>(), declval<D>()));

        iterator() = default;
        constexpr iterator(I first, S end, D count)
            : first_(first), last_(first), end_(end), count_(count)
        {
            for (D remaining = count - 1; remaining > 0 && last_ != end_; --remaining)
                ++last_;
        }

        constexpr value_type operator*() const
        {
            return views::counted(first_, count_);
        }
        constexpr iterator& operator++()
        {
            ++first_;
            ++last_;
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
            return a.first_ == b.first_;
        }
        friend constexpr bool operator==(const iterator& it, default_sentinel_t)
        {
            return it.last_ == it.end_;
        }
    };

public:
    slide_view() requires default_initializable<V> : base_(), count_(1) {}
    constexpr explicit slide_view(V base, range_difference_t<V> count)
        : base_(std::move(base)), count_(count)
    {
        if (count_ <= 0)
            ::cx::detail::slide::invalid_window();
    }

    constexpr V base() const& requires copy_constructible<V> { return base_; }
    constexpr V base() && { return std::move(base_); }
    constexpr range_difference_t<V> window_size() const noexcept { return count_; }

    constexpr auto begin()
    {
        return iterator<false>(ranges::begin(base_), ranges::end(base_), count_);
    }
    constexpr auto begin() const requires forward_range<const V>
    {
        using D = range_difference_t<const V>;
        return iterator<true>(ranges::begin(base_), ranges::end(base_), static_cast<D>(count_));
    }
    constexpr default_sentinel_t end() const noexcept { return {}; }

    constexpr auto size() requires sized_range<V>
    {
        auto n = ranges::size(base_);
        using U = decltype(n);
        return n < count_ ? U(0) : U(n - count_ + 1);
    }
    constexpr auto size() const requires sized_range<const V> && forward_range<const V>
    {
        auto n = ranges::size(base_);
        using U = decltype(n);
        return n < count_ ? U(0) : U(n - count_ + 1);
    }
};

template<class R>
slide_view(R&&, range_difference_t<R>) -> slide_view<views::all_t<R>>;

namespace views {
namespace __cx_slide {
template<class N>
struct closure : range_adaptor_closure<closure<N>>
{
    N count;
    constexpr explicit closure(N n) : count(n)
    {
        if (n <= 0)
            ::cx::detail::slide::invalid_window();
    }
    template<viewable_range R> requires forward_range<R>
    constexpr auto operator()(R&& r) const
    {
        using D = range_difference_t<R>;
        return slide_view<all_t<R>>(all(std::forward<R>(r)),
            ::cx::detail::slide::window_size<D>(count));
    }
};

struct fn
{
    template<viewable_range R, integral N> requires forward_range<R> && (!same_as<N, bool>)
    constexpr auto operator()(R&& r, N n) const
    {
        return closure<N>(n)(std::forward<R>(r));
    }
    template<integral N> requires (!same_as<N, bool>)
    constexpr auto operator()(N n) const { return closure<N>(n); }
};
}
inline constexpr __cx_slide::fn slide{};
}
}
#endif

// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <iterator>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>

#if __cplusplus > 202002L && !defined(__cpp_lib_ranges_enumerate)
namespace std::ranges {

template<view V> requires input_range<V>
class enumerate_view : public view_interface<enumerate_view<V>> {
    V base_;

    template<bool Const>
    using base_t = conditional_t<Const, const V, V>;

    template<bool Const>
    class iterator {
        using Base = base_t<Const>;
        using index_type = range_difference_t<Base>;
        iterator_t<Base> current_{};
        index_type index_ = 0;
        friend class enumerate_view;
        template<bool> friend class iterator;

        constexpr iterator(iterator_t<Base> current, index_type index)
            : current_(std::move(current)), index_(index) {}

    public:
        using iterator_concept = conditional_t<random_access_range<Base>,
            random_access_iterator_tag, conditional_t<bidirectional_range<Base>,
            bidirectional_iterator_tag, conditional_t<forward_range<Base>,
            forward_iterator_tag, input_iterator_tag>>>;
        using iterator_category = input_iterator_tag;
        using difference_type = index_type;
        using value_type = tuple<index_type, range_value_t<Base>>;

        iterator() requires default_initializable<iterator_t<Base>> = default;

        constexpr iterator(iterator<!Const> other)
            requires (Const && convertible_to<iterator_t<V>, iterator_t<Base>>)
            : current_(std::move(other.current_)), index_(other.index_) {}

        constexpr const iterator_t<Base>& base() const & noexcept { return current_; }
        constexpr iterator_t<Base> base() && { return std::move(current_); }
        constexpr index_type index() const noexcept { return index_; }

        constexpr auto operator*() const {
            return tuple<index_type, range_reference_t<Base>>(index_, *current_);
        }
        constexpr iterator& operator++() { ++current_; ++index_; return *this; }
        constexpr void operator++(int) { ++*this; }
        constexpr iterator operator++(int) requires forward_range<Base> {
            auto old = *this; ++*this; return old;
        }
        constexpr iterator& operator--() requires bidirectional_range<Base> {
            --current_; --index_; return *this;
        }
        constexpr iterator operator--(int) requires bidirectional_range<Base> {
            auto old = *this; --*this; return old;
        }
        constexpr iterator& operator+=(difference_type n) requires random_access_range<Base> {
            current_ += n; index_ += n; return *this;
        }
        constexpr iterator& operator-=(difference_type n) requires random_access_range<Base> {
            current_ -= n; index_ -= n; return *this;
        }
        constexpr auto operator[](difference_type n) const requires random_access_range<Base> {
            return tuple<index_type, range_reference_t<Base>>(index_ + n, current_[n]);
        }
        friend constexpr iterator operator+(iterator i, difference_type n)
            requires random_access_range<Base> { i += n; return i; }
        friend constexpr iterator operator+(difference_type n, iterator i)
            requires random_access_range<Base> { i += n; return i; }
        friend constexpr iterator operator-(iterator i, difference_type n)
            requires random_access_range<Base> { i -= n; return i; }
        friend constexpr difference_type operator-(const iterator& a, const iterator& b)
            requires sized_sentinel_for<iterator_t<Base>, iterator_t<Base>> {
            return a.current_ - b.current_;
        }
        friend constexpr bool operator==(const iterator& a, const iterator& b)
            requires equality_comparable<iterator_t<Base>> { return a.current_ == b.current_; }
        friend constexpr bool operator<(const iterator& a, const iterator& b)
            requires random_access_range<Base> { return a.current_ < b.current_; }
        friend constexpr bool operator>(const iterator& a, const iterator& b)
            requires random_access_range<Base> { return b < a; }
        friend constexpr bool operator<=(const iterator& a, const iterator& b)
            requires random_access_range<Base> { return !(b < a); }
        friend constexpr bool operator>=(const iterator& a, const iterator& b)
            requires random_access_range<Base> { return !(a < b); }
        friend constexpr auto iter_move(const iterator& i)
            noexcept(noexcept(tuple<index_type, range_rvalue_reference_t<Base>>(
                i.index_, ranges::iter_move(i.current_)))) {
            return tuple<index_type, range_rvalue_reference_t<Base>>(
                i.index_, ranges::iter_move(i.current_));
        }
    };

    template<bool Const>
    class sentinel {
        using Base = base_t<Const>;
        sentinel_t<Base> end_{};
        friend class enumerate_view;
        template<bool> friend class sentinel;
        constexpr explicit sentinel(sentinel_t<Base> end) : end_(std::move(end)) {}
    public:
        sentinel() = default;
        constexpr sentinel(sentinel<!Const> other)
            requires (Const && convertible_to<sentinel_t<V>, sentinel_t<Base>>)
            : end_(std::move(other.end_)) {}
        template<bool C> requires sentinel_for<sentinel_t<Base>, iterator_t<base_t<C>>>
        friend constexpr bool operator==(const iterator<C>& i, const sentinel& s) {
            return i.base() == s.end_;
        }
        template<bool C> requires sized_sentinel_for<sentinel_t<Base>, iterator_t<base_t<C>>>
        friend constexpr range_difference_t<base_t<C>> operator-(const sentinel& s, const iterator<C>& i) {
            return s.end_ - i.base();
        }
        template<bool C> requires sized_sentinel_for<sentinel_t<Base>, iterator_t<base_t<C>>>
        friend constexpr range_difference_t<base_t<C>> operator-(const iterator<C>& i, const sentinel& s) {
            return i.base() - s.end_;
        }
    };

public:
    enumerate_view() requires default_initializable<V> = default;
    constexpr explicit enumerate_view(V base) : base_(std::move(base)) {}
    constexpr V base() const & requires copy_constructible<V> { return base_; }
    constexpr V base() && { return std::move(base_); }

    constexpr auto begin() { return iterator<false>(ranges::begin(base_), 0); }
    constexpr auto begin() const requires input_range<const V> {
        return iterator<true>(ranges::begin(base_), 0);
    }
    constexpr auto end() {
        if constexpr (forward_range<V> && common_range<V> && sized_range<V>)
            return iterator<false>(ranges::end(base_), static_cast<range_difference_t<V>>(ranges::size(base_)));
        else
            return sentinel<false>(ranges::end(base_));
    }
    constexpr auto end() const requires input_range<const V> {
        if constexpr (forward_range<const V> && common_range<const V> && sized_range<const V>)
            return iterator<true>(ranges::end(base_), static_cast<range_difference_t<const V>>(ranges::size(base_)));
        else
            return sentinel<true>(ranges::end(base_));
    }
    constexpr auto size() requires sized_range<V> { return ranges::size(base_); }
    constexpr auto size() const requires sized_range<const V> { return ranges::size(base_); }
};

template<class R> enumerate_view(R&&) -> enumerate_view<views::all_t<R>>;

template<class V>
inline constexpr bool enable_borrowed_range<enumerate_view<V>> = enable_borrowed_range<V>;

namespace views {
struct _CxEnumerate : range_adaptor_closure<_CxEnumerate> {
    template<viewable_range R> requires input_range<R>
    constexpr auto operator()(R&& r) const {
        return enumerate_view<all_t<R>>(all(std::forward<R>(r)));
    }
};
inline constexpr _CxEnumerate enumerate{};
}
}
#endif

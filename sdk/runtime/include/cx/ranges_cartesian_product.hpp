// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <iterator>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>

#if __cplusplus > 202002L && (!defined(__cpp_lib_ranges_cartesian_product) || __cpp_lib_ranges_cartesian_product < 202207L)

namespace std::ranges {

template<forward_range First, forward_range Second>
    requires view<First> && view<Second>
class cartesian_product_view : public view_interface<cartesian_product_view<First, Second>>
{
    First first_;
    Second second_;

    template<bool Const, class T>
    using base_type = conditional_t<Const, const T, T>;

    template<bool Const>
    class iterator
    {
        using A = base_type<Const, First>;
        using B = base_type<Const, Second>;
        using I = iterator_t<A>;
        using J = iterator_t<B>;

        I current_first_{};
        sentinel_t<A> end_first_{};
        J current_second_{};
        J begin_second_{};
        sentinel_t<B> end_second_{};
        bool done_ = true;

    public:
        using iterator_concept = forward_iterator_tag;
        using iterator_category = input_iterator_tag;
        using value_type = tuple<range_value_t<A>, range_value_t<B>>;
        using difference_type = common_type_t<range_difference_t<A>, range_difference_t<B>>;

        iterator() = default;

        constexpr iterator(I first, sentinel_t<A> first_end, J second, sentinel_t<B> second_end)
            : current_first_(std::move(first)), end_first_(std::move(first_end)),
              current_second_(second), begin_second_(std::move(second)),
              end_second_(std::move(second_end)),
              done_(current_first_ == end_first_ || current_second_ == end_second_) {}

        constexpr auto operator*() const
        {
            return tuple<range_reference_t<A>, range_reference_t<B>>(
                *current_first_, *current_second_);
        }

        constexpr iterator& operator++()
        {
            ++current_second_;
            if (current_second_ == end_second_) {
                ++current_first_;
                if (current_first_ == end_first_)
                    done_ = true;
                else
                    current_second_ = begin_second_;
            }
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
            if (a.done_ || b.done_)
                return a.done_ == b.done_;
            return a.current_first_ == b.current_first_ && a.current_second_ == b.current_second_;
        }

        friend constexpr bool operator==(const iterator& it, default_sentinel_t) noexcept
        {
            return it.done_;
        }

        friend constexpr auto iter_move(const iterator& it)
        {
            return tuple<range_rvalue_reference_t<A>, range_rvalue_reference_t<B>>(
                ranges::iter_move(it.current_first_), ranges::iter_move(it.current_second_));
        }
    };

    template<bool Const, class A, class B>
    static constexpr auto make_begin(A& first, B& second)
    {
        return iterator<Const>(ranges::begin(first), ranges::end(first),
                               ranges::begin(second), ranges::end(second));
    }

public:
    cartesian_product_view() requires default_initializable<First> && default_initializable<Second> = default;

    constexpr explicit cartesian_product_view(First first, Second second)
        : first_(std::move(first)), second_(std::move(second)) {}

    constexpr auto begin() { return make_begin<false>(first_, second_); }

    constexpr auto begin() const requires forward_range<const First> && forward_range<const Second>
    {
        return make_begin<true>(first_, second_);
    }

    constexpr default_sentinel_t end() const noexcept { return {}; }
};

namespace views {
struct __cx_cartesian_product_fn
{
    template<viewable_range A, viewable_range B>
        requires forward_range<A> && forward_range<B>
    constexpr auto operator()(A&& first, B&& second) const
    {
        return cartesian_product_view<all_t<A>, all_t<B>>(
            all(std::forward<A>(first)), all(std::forward<B>(second)));
    }
};
inline constexpr __cx_cartesian_product_fn cartesian_product{};
}
}
#endif

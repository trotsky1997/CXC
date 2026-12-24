// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <exception>
#include <iterator>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace cx::ranges {

namespace detail {

template<class... R>
concept concat_compatible = sizeof...(R) > 0 &&
    (std::ranges::input_range<R> && ...) &&
    requires {
        typename std::common_type_t<std::ranges::range_value_t<R>...>;
        typename std::common_reference_t<std::ranges::range_reference_t<R>...>;
        typename std::common_reference_t<std::ranges::range_rvalue_reference_t<R>...>;
    } &&
    std::common_reference_with<
        std::common_reference_t<std::ranges::range_reference_t<R>...>&&,
        std::common_type_t<std::ranges::range_value_t<R>...>&> &&
    std::common_reference_with<
        std::common_reference_t<std::ranges::range_reference_t<R>...>&&,
        std::common_reference_t<std::ranges::range_rvalue_reference_t<R>...>&&> &&
    std::common_reference_with<
        std::common_reference_t<std::ranges::range_rvalue_reference_t<R>...>&&,
        const std::common_type_t<std::ranges::range_value_t<R>...>&>;

template<bool Const, class T>
using concat_base_t = std::conditional_t<Const, const T, T>;

}

// Iterators retain a pointer to the view so they can enter subsequent bases.
// The view and its bases must remain alive while its iterators are used.
template<std::ranges::view... Views>
    requires detail::concat_compatible<Views...>
class concat_view : public std::ranges::view_interface<concat_view<Views...>>
{
    std::tuple<Views...> bases_;
    static constexpr std::size_t count = sizeof...(Views);

    template<bool Const>
    class iterator
    {
        using parent_type = detail::concat_base_t<Const, concat_view>;
        template<class V>
        using base_type = detail::concat_base_t<Const, V>;
        using current_type = std::variant<std::monostate,
            std::ranges::iterator_t<base_type<Views>>...>;
        using reference = std::common_reference_t<
            std::ranges::range_reference_t<base_type<Views>>...>;
        using rvalue_reference = std::common_reference_t<
            std::ranges::range_rvalue_reference_t<base_type<Views>>...>;
        static constexpr bool forward = (std::ranges::forward_range<base_type<Views>> && ...);

        parent_type* parent_ = nullptr;
        current_type current_;

        template<std::size_t I>
        constexpr void enter()
        {
            if constexpr (I == count) {
                current_.template emplace<0>();
            } else {
                auto& base = std::get<I>(parent_->bases_);
                auto first = std::ranges::begin(base);
                if (first == std::ranges::end(base)) {
                    enter<I + 1>();
                } else {
                    current_.template emplace<I + 1>(std::move(first));
                }
            }
        }

        template<std::size_t I>
        constexpr reference read() const
        {
            if constexpr (I == count) {
                std::terminate();
            } else {
                if (current_.index() == I + 1)
                    return static_cast<reference>(*std::get<I + 1>(current_));
                return read<I + 1>();
            }
        }

        template<std::size_t I>
        constexpr rvalue_reference move_read() const
        {
            if constexpr (I == count) {
                std::terminate();
            } else {
                if (current_.index() == I + 1)
                    return static_cast<rvalue_reference>(
                        std::ranges::iter_move(std::get<I + 1>(current_)));
                return move_read<I + 1>();
            }
        }

        template<std::size_t I>
        constexpr void advance()
        {
            if constexpr (I < count) {
                if (current_.index() == I + 1) {
                    auto& it = std::get<I + 1>(current_);
                    ++it;
                    if (it == std::ranges::end(std::get<I>(parent_->bases_)))
                        enter<I + 1>();
                } else {
                    advance<I + 1>();
                }
            }
        }

        friend class concat_view;
        constexpr explicit iterator(parent_type* parent) : parent_(parent)
        {
            enter<0>();
        }

    public:
        using iterator_concept = std::conditional_t<forward,
            std::forward_iterator_tag, std::input_iterator_tag>;
        using iterator_category = std::input_iterator_tag;
        using value_type = std::common_type_t<std::ranges::range_value_t<base_type<Views>>...>;
        using difference_type = std::common_type_t<
            std::ranges::range_difference_t<base_type<Views>>...>;

        constexpr iterator() = default;

        constexpr reference operator*() const { return read<0>(); }
        constexpr iterator& operator++()
        {
            advance<0>();
            return *this;
        }

        constexpr void operator++(int) requires (!forward) { ++*this; }
        constexpr iterator operator++(int) requires forward
        {
            auto old = *this;
            ++*this;
            return old;
        }

        friend constexpr bool operator==(const iterator& a, const iterator& b)
            requires forward
        {
            return a.parent_ == b.parent_ && a.current_ == b.current_;
        }

        friend constexpr bool operator==(const iterator& it, std::default_sentinel_t) noexcept
        {
            return it.current_.index() == 0;
        }

        friend constexpr rvalue_reference iter_move(const iterator& it)
        {
            return it.template move_read<0>();
        }
    };

    template<class Tuple, std::size_t... I>
    static constexpr auto total_size(Tuple& bases, std::index_sequence<I...>)
    {
        using size_type = std::common_type_t<
            decltype(std::ranges::size(std::get<I>(bases)))...>;
        return (size_type{} + ... + static_cast<size_type>(
            std::ranges::size(std::get<I>(bases))));
    }

public:
    constexpr concat_view() requires (std::default_initializable<Views> && ...) = default;

    constexpr explicit concat_view(Views... views) : bases_(std::move(views)...) {}

    constexpr auto begin() { return iterator<false>(this); }
    constexpr auto begin() const requires detail::concat_compatible<const Views...>
    {
        return iterator<true>(this);
    }
    constexpr std::default_sentinel_t end() const noexcept { return {}; }

    constexpr auto size() requires (std::ranges::sized_range<Views> && ...)
    {
        return total_size(bases_, std::index_sequence_for<Views...>{});
    }
    constexpr auto size() const requires (std::ranges::sized_range<const Views> && ...)
    {
        return total_size(bases_, std::index_sequence_for<Views...>{});
    }
};

template<class... R>
concat_view(R&&...) -> concat_view<std::views::all_t<R>...>;

}

namespace cx::views {

struct concat_fn
{
    template<std::ranges::viewable_range... R>
        requires (::cx::ranges::detail::concat_compatible<std::views::all_t<R>...>)
    constexpr auto operator()(R&&... ranges) const
    {
        return ::cx::ranges::concat_view<std::views::all_t<R>...>(
            std::views::all(std::forward<R>(ranges))...);
    }
};
inline constexpr concat_fn concat{};

}

#if __cplusplus > 202002L && !defined(__cpp_lib_ranges_concat)
namespace std::ranges {
using ::cx::ranges::concat_view;
namespace views {
using ::cx::views::concat;
}
}
#endif

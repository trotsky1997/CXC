// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <iterator>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>

// Use the library implementation when it provides C++23 zip.
#if __cplusplus > 202002L && !defined(__cpp_lib_ranges_zip)
namespace std::ranges {

// Freestanding subset: input and forward iteration, a distinct sentinel,
// and size when all bases are sized. Bidirectional/random-access operations
// and the standard's common-range optimizations are not provided.
template<view... Views>
    requires (sizeof...(Views) > 0) && (input_range<Views> && ...)
class zip_view : public view_interface<zip_view<Views...>> {
    tuple<Views...> bases_;

    template<bool Const>
    using base_tuple = tuple<conditional_t<Const, const Views, Views>...>;

    template<bool Const>
    class sentinel;

    template<bool Const>
    class iterator {
        tuple<iterator_t<conditional_t<Const, const Views, Views>>...> current_;
        using indices = index_sequence_for<Views...>;

        template<size_t... I>
        constexpr auto read(index_sequence<I...>) const {
            return tuple<range_reference_t<conditional_t<Const, const Views, Views>>...>(
                *get<I>(current_)...);
        }

        template<size_t... I>
        constexpr void advance(index_sequence<I...>) {
            (++get<I>(current_), ...);
        }

        template<size_t... I>
        constexpr bool same_position(const iterator& other, index_sequence<I...>) const {
            return ((get<I>(current_) == get<I>(other.current_)) || ...);
        }

        template<size_t... I>
        constexpr auto move_read(index_sequence<I...>) const {
            return tuple<range_rvalue_reference_t<conditional_t<Const, const Views, Views>>...>(
                ranges::iter_move(get<I>(current_))...);
        }

    public:
        using iterator_concept = conditional_t<
            (forward_range<conditional_t<Const, const Views, Views>> && ...),
            forward_iterator_tag, input_iterator_tag>;
        using value_type = tuple<range_value_t<conditional_t<Const, const Views, Views>>...>;
        using difference_type = common_type_t<
            range_difference_t<conditional_t<Const, const Views, Views>>...>;

        constexpr iterator() requires (default_initializable<
            iterator_t<conditional_t<Const, const Views, Views>>> && ...) = default;

        constexpr explicit iterator(decltype(current_) current)
            : current_(std::move(current)) {}

        constexpr const auto& current() const noexcept { return current_; }
        constexpr auto operator*() const { return read(indices{}); }

        constexpr iterator& operator++() {
            advance(indices{});
            return *this;
        }

        constexpr void operator++(int)
            requires (!(forward_range<conditional_t<Const, const Views, Views>> && ...)) {
            ++*this;
        }

        constexpr iterator operator++(int)
            requires (forward_range<conditional_t<Const, const Views, Views>> && ...) {
            auto old = *this;
            ++*this;
            return old;
        }

        friend constexpr bool operator==(const iterator& a, const iterator& b)
            requires (forward_range<conditional_t<Const, const Views, Views>> && ...) {
            return a.same_position(b, indices{});
        }

        friend constexpr auto iter_move(const iterator& i) {
            return i.move_read(indices{});
        }
    };

    template<bool Const>
    class sentinel {
        tuple<sentinel_t<conditional_t<Const, const Views, Views>>...> ends_;

        template<size_t... I>
        constexpr bool reached(const iterator<Const>& i, index_sequence<I...>) const {
            return ((get<I>(i.current()) == get<I>(ends_)) || ...);
        }

    public:
        constexpr sentinel() = default;
        constexpr explicit sentinel(decltype(ends_) ends) : ends_(std::move(ends)) {}

        friend constexpr bool operator==(const iterator<Const>& i, const sentinel& s) {
            return s.reached(i, index_sequence_for<Views...>{});
        }
    };

    template<bool Const, class Bases>
    static constexpr auto make_begin(Bases& bases) {
        return std::apply([](auto&... r) {
            return iterator<Const>(tuple<decltype(ranges::begin(r))...>(ranges::begin(r)...));
        }, bases);
    }

    template<bool Const, class Bases>
    static constexpr auto make_end(Bases& bases) {
        return std::apply([](auto&... r) {
            return sentinel<Const>(tuple<decltype(ranges::end(r))...>(ranges::end(r)...));
        }, bases);
    }

    template<class Bases>
    static constexpr auto min_size(Bases& bases) {
        return std::apply([](auto& first, auto&... rest) {
            using size_type = common_type_t<decltype(ranges::size(first)),
                decltype(ranges::size(rest))...>;
            size_type result = ranges::size(first);
            ((result = result < static_cast<size_type>(ranges::size(rest))
                ? result : static_cast<size_type>(ranges::size(rest))), ...);
            return result;
        }, bases);
    }

public:
    constexpr zip_view() requires (default_initializable<Views> && ...) = default;
    constexpr explicit zip_view(Views... views) : bases_(std::move(views)...) {}

    constexpr auto begin() { return make_begin<false>(bases_); }
    constexpr auto end() { return make_end<false>(bases_); }
    constexpr auto begin() const requires (range<const Views> && ...) &&
        (input_range<const Views> && ...) { return make_begin<true>(bases_); }
    constexpr auto end() const requires (input_range<const Views> && ...) {
        return make_end<true>(bases_);
    }
    constexpr auto size() requires (sized_range<Views> && ...) { return min_size(bases_); }
    constexpr auto size() const requires (sized_range<const Views> && ...) {
        return min_size(bases_);
    }
};

template<class... R>
zip_view(R&&...) -> zip_view<views::all_t<R>...>;

template<class... Views>
inline constexpr bool enable_borrowed_range<zip_view<Views...>> =
    (enable_borrowed_range<Views> && ...);

namespace views {
struct __cx_zip_fn {
    constexpr auto operator()() const { return empty_view<tuple<>>{}; }

    template<viewable_range... R>
        requires (sizeof...(R) > 0) && (input_range<R> && ...)
    constexpr auto operator()(R&&... r) const {
        return zip_view<all_t<R>...>(all(std::forward<R>(r))...);
    }
};
inline constexpr __cx_zip_fn zip{};
}
}
#endif

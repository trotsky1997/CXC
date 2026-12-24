// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

#if __cplusplus > 202002L && (!defined(__cpp_lib_ranges_chunk_by) || __cpp_lib_ranges_chunk_by < 202202L)

namespace cx::detail::chunk_by {
template<class F, class I>
concept binary_predicate =
    std::move_constructible<F> &&
    std::is_object_v<F> &&
    std::indirect_binary_predicate<std::reference_wrapper<F>, I, I>;

template<class T>
    requires std::move_constructible<T> && std::is_object_v<T>
class movable_box {
    std::optional<T> val_;

public:
    constexpr movable_box() noexcept(std::is_nothrow_default_constructible_v<T>)
        requires std::default_initializable<T>
        : val_(std::in_place) {}

    constexpr explicit movable_box(const T& value)
        noexcept(std::is_nothrow_copy_constructible_v<T>)
        requires std::copy_constructible<T>
        : val_(value) {}

    constexpr explicit movable_box(T&& value)
        noexcept(std::is_nothrow_move_constructible_v<T>)
        : val_(std::move(value)) {}

    movable_box(const movable_box&) = default;
    movable_box(movable_box&&) = default;

    constexpr movable_box& operator=(const movable_box&)
        requires std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T> = default;

    constexpr movable_box& operator=(const movable_box& other)
        noexcept(std::is_nothrow_copy_constructible_v<T>)
        requires std::copy_constructible<T> && (!(std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T>))
    {
        if (this != &other) {
            if (other.val_.has_value())
                val_.emplace(*other.val_);
            else
                val_.reset();
        }
        return *this;
    }

    constexpr movable_box& operator=(movable_box&&)
        requires std::is_move_constructible_v<T> && std::is_move_assignable_v<T> = default;

    constexpr movable_box& operator=(movable_box&& other)
        noexcept(std::is_nothrow_move_constructible_v<T>)
        requires (!(std::is_move_constructible_v<T> && std::is_move_assignable_v<T>))
    {
        if (this != &other) {
            if (other.val_.has_value())
                val_.emplace(std::move(*other.val_));
            else
                val_.reset();
        }
        return *this;
    }

    constexpr bool has_value() const noexcept { return val_.has_value(); }
    constexpr T& operator*() noexcept { return *val_; }
    constexpr const T& operator*() const noexcept { return *val_; }
};

template<class T>
class non_propagating_cache {
    std::optional<T> val_;

public:
    non_propagating_cache() = default;

    constexpr non_propagating_cache(const non_propagating_cache&) noexcept {}

    constexpr non_propagating_cache(non_propagating_cache&& other) noexcept
    {
        other.val_.reset();
    }

    constexpr non_propagating_cache& operator=(const non_propagating_cache& other) noexcept
    {
        if (this != &other)
            val_.reset();
        return *this;
    }

    constexpr non_propagating_cache& operator=(non_propagating_cache&& other) noexcept
    {
        if (this != &other) {
            val_.reset();
            other.val_.reset();
        }
        return *this;
    }

    constexpr bool has_value() const noexcept { return val_.has_value(); }
    constexpr T& operator*() noexcept { return *val_; }
    constexpr const T& operator*() const noexcept { return *val_; }

    template<class... Args>
    constexpr T& emplace(Args&&... args)
    {
        return val_.emplace(std::forward<Args>(args)...);
    }
};
}

namespace std::ranges {
template<forward_range V, class Pred>
    requires view<V> && ::cx::detail::chunk_by::binary_predicate<Pred, iterator_t<V>>
class chunk_by_view : public view_interface<chunk_by_view<V, Pred>> {
    V base_;
    ::cx::detail::chunk_by::movable_box<Pred> pred_;
    ::cx::detail::chunk_by::non_propagating_cache<iterator_t<V>> begin_;

    constexpr iterator_t<V> find_next(iterator_t<V> current)
    {
        auto last = ranges::end(base_);
        if (current == last)
            return current;
        auto next = ranges::next(current);
        while (next != last && static_cast<bool>(std::invoke(*pred_, *current, *next))) {
            ++current;
            ++next;
        }
        return next;
    }

    constexpr iterator_t<V> find_prev(iterator_t<V> current)
        requires bidirectional_range<V>
    {
        auto first = ranges::begin(base_);
        if (current == first)
            return first;
        --current;
        while (current != first) {
            auto prev = ranges::prev(current);
            if (!static_cast<bool>(std::invoke(*pred_, *prev, *current)))
                break;
            current = std::move(prev);
        }
        return current;
    }

    class iterator {
        chunk_by_view* parent_ = nullptr;
        iterator_t<V> current_{};
        iterator_t<V> next_{};\n
        constexpr iterator(chunk_by_view& parent, iterator_t<V> current, iterator_t<V> next)
            : parent_(std::addressof(parent))
            , current_(std::move(current))
            , next_(std::move(next)) {}

        friend chunk_by_view;

    public:
        using value_type = subrange<iterator_t<V>>;
        using difference_type = range_difference_t<V>;
        using iterator_category = input_iterator_tag;
        using iterator_concept = conditional_t<bidirectional_range<V>,
            bidirectional_iterator_tag, forward_iterator_tag>;

        iterator() = default;

        constexpr value_type operator*() const
        {
            return subrange(current_, next_);
        }

        constexpr iterator& operator++()
        {
            current_ = next_;
            next_ = parent_->find_next(current_);
            return *this;
        }

        constexpr iterator operator++(int)
        {
            auto old = *this;
            ++*this;
            return old;
        }

        constexpr iterator& operator--() requires bidirectional_range<V>
        {
            next_ = current_;
            current_ = parent_->find_prev(current_);
            return *this;
        }

        constexpr iterator operator--(int) requires bidirectional_range<V>
        {
            auto old = *this;
            --*this;
            return old;
        }

        friend constexpr bool operator==(const iterator& a, const iterator& b)
        {
            return a.current_ == b.current_;
        }

        friend constexpr bool operator==(const iterator& it, default_sentinel_t)
        {
            return it.current_ == it.next_;
        }
    };

public:
    chunk_by_view() requires default_initializable<V> && default_initializable<Pred> = default;

    constexpr explicit chunk_by_view(V base, Pred pred)
        : base_(std::move(base)), pred_(std::move(pred)) {}

    constexpr V base() const& requires copy_constructible<V> { return base_; }
    constexpr V base() && { return std::move(base_); }
    constexpr const Pred& pred() const { return *pred_; }

    constexpr iterator begin()
    {
        auto first = ranges::begin(base_);
        if (!begin_.has_value())
            begin_.emplace(find_next(first));
        return iterator(*this, std::move(first), *begin_);
    }

    constexpr auto end()
    {
        if constexpr (common_range<V>)
            return iterator(*this, ranges::end(base_), ranges::end(base_));
        else
            return default_sentinel;
    }
};

template<class R, class Pred>
chunk_by_view(R&&, Pred) -> chunk_by_view<views::all_t<R>, Pred>;

namespace views {
namespace __cx_chunk_by {
template<class Pred>
struct closure : range_adaptor_closure<closure<Pred>> {
    Pred pred;

    constexpr explicit closure(Pred p) : pred(std::move(p)) {}

    template<viewable_range R>
        requires copy_constructible<Pred> &&
                 requires(R&& r, const Pred& p) { chunk_by_view(std::forward<R>(r), p); }
    constexpr auto operator()(R&& r) const&
    {
        return chunk_by_view(std::forward<R>(r), pred);
    }

    template<viewable_range R>
        requires requires(R&& r, Pred&& p) { chunk_by_view(std::forward<R>(r), std::move(p)); }
    constexpr auto operator()(R&& r) &&
    {
        return chunk_by_view(std::forward<R>(r), std::move(pred));
    }
};

struct fn {
    template<viewable_range R, class Pred>
        requires requires(R&& r, Pred&& pred) {
            chunk_by_view(std::forward<R>(r), std::forward<Pred>(pred));
        }
    constexpr auto operator()(R&& r, Pred&& pred) const
    {
        return chunk_by_view(std::forward<R>(r), std::forward<Pred>(pred));
    }

    template<class Pred>
        requires is_object_v<decay_t<Pred>> &&
                 move_constructible<decay_t<Pred>> &&
                 constructible_from<decay_t<Pred>, Pred>
    constexpr auto operator()(Pred&& pred) const
    {
        return closure<decay_t<Pred>>(std::forward<Pred>(pred));
    }
};
}
inline constexpr __cx_chunk_by::fn chunk_by{};
}
}
#endif

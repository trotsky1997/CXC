// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <compare>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

namespace cx::ranges {

// Iterators refer to the value owned by the view. The view must remain alive
// and must not be moved from or assigned while its iterators are in use.
template<class T>
    requires std::is_object_v<T> && std::move_constructible<T>
class repeat_view : public std::ranges::view_interface<repeat_view<T>>
{
    std::optional<T> value_;
    std::ptrdiff_t count_ = 0;

    class iterator
    {
        const T* value_ = nullptr;
        std::ptrdiff_t position_ = 0;

    public:
        using iterator_concept = std::random_access_iterator_tag;
        using iterator_category = std::random_access_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using reference = const T&;
        using pointer = const T*;

        constexpr iterator() noexcept = default;
        constexpr iterator(const T* value, difference_type position) noexcept
            : value_(value), position_(position) {}

        constexpr reference operator*() const noexcept { return *value_; }
        constexpr pointer operator->() const noexcept { return value_; }
        constexpr reference operator[](difference_type) const noexcept { return *value_; }

        constexpr iterator& operator++() noexcept { ++position_; return *this; }
        constexpr iterator operator++(int) noexcept { auto old = *this; ++*this; return old; }
        constexpr iterator& operator--() noexcept { --position_; return *this; }
        constexpr iterator operator--(int) noexcept { auto old = *this; --*this; return old; }
        constexpr iterator& operator+=(difference_type n) noexcept { position_ += n; return *this; }
        constexpr iterator& operator-=(difference_type n) noexcept { position_ -= n; return *this; }

        friend constexpr iterator operator+(iterator it, difference_type n) noexcept { return it += n; }
        friend constexpr iterator operator+(difference_type n, iterator it) noexcept { return it += n; }
        friend constexpr iterator operator-(iterator it, difference_type n) noexcept { return it -= n; }
        friend constexpr difference_type operator-(const iterator& a, const iterator& b) noexcept
        { return a.position_ - b.position_; }

        friend constexpr bool operator==(const iterator&, const iterator&) noexcept = default;
        friend constexpr auto operator<=>(const iterator&, const iterator&) noexcept = default;
    };

public:
    constexpr repeat_view() requires std::default_initializable<T>
        : value_(std::in_place) {}

    template<class U>
        requires std::constructible_from<T, U>
    constexpr explicit repeat_view(U&& value, std::ptrdiff_t count)
        : value_(std::in_place, std::forward<U>(value)), count_(count)
    {
        if (count < 0)
            __builtin_trap();
    }

    constexpr repeat_view(const repeat_view&) = default;
    constexpr repeat_view(repeat_view&&) = default;

    // Reconstruct the value when T can be constructed but cannot be assigned.
    constexpr repeat_view& operator=(const repeat_view& other)
        requires std::copy_constructible<T>
    {
        if (this != std::addressof(other))
        {
            if (other.value_)
                value_.emplace(*other.value_);
            else
                value_.reset();
            count_ = other.count_;
        }
        return *this;
    }

    constexpr repeat_view& operator=(repeat_view&& other)
        noexcept(std::is_nothrow_move_constructible_v<T>)
    {
        if (this != std::addressof(other))
        {
            if (other.value_)
                value_.emplace(std::move(*other.value_));
            else
                value_.reset();
            count_ = other.count_;
        }
        return *this;
    }

    constexpr iterator begin() const noexcept
    {
        return iterator(value_ ? std::addressof(*value_) : nullptr, 0);
    }
    constexpr iterator end() const noexcept
    {
        return iterator(value_ ? std::addressof(*value_) : nullptr, count_);
    }
    constexpr std::size_t size() const noexcept { return static_cast<std::size_t>(count_); }
};

template<class T>
repeat_view(T, std::ptrdiff_t) -> repeat_view<T>;

}

namespace cx::views {
struct repeat_fn
{
    template<class T>
        requires std::move_constructible<std::decay_t<T>> &&
                 std::constructible_from<std::decay_t<T>, T>
    constexpr auto operator()(T&& value, std::ptrdiff_t count) const
    {
        return ::cx::ranges::repeat_view<std::decay_t<T>>(std::forward<T>(value), count);
    }
};
inline constexpr repeat_fn repeat{};
}

// Match the standard finite repeat interface on libraries without repeat_view.
#if __cplusplus > 202002L && !defined(__cpp_lib_ranges_repeat)
namespace std::ranges {
using ::cx::ranges::repeat_view;
namespace views {
using ::cx::views::repeat;
}
}
#endif

// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/queue.hpp is freestanding. Use <queue> in hosted programs."
#endif
#ifndef _GLIBCXX_QUEUE
#define _GLIBCXX_QUEUE 1
#include "container_adaptor.hpp"

namespace std {
template<class T, class Container = deque<T>>
class queue {
    static_assert(is_same_v<T, typename Container::value_type>, "queue value_type must match its container");
public:
    using container_type = Container;
    using value_type = typename Container::value_type;
    using reference = typename Container::reference;
    using const_reference = typename Container::const_reference;
    using size_type = typename Container::size_type;
protected:
    Container c;
public:
    queue() = default;
    explicit queue(const Container& values) requires is_copy_constructible_v<T> {
        cx::detail::adaptor::copy_sequence(c, values);
    }
    explicit queue(Container&& values) noexcept(is_nothrow_move_constructible_v<Container>) : c(std::move(values)) {}
    template<input_iterator It, sentinel_for<It> End>
    queue(It first, End last) { cx::detail::adaptor::append_sequence(c, first, last); }
    template<ranges::input_range R>
    queue(from_range_t, R&& range) : queue(ranges::begin(range), ranges::end(range)) {}
    queue(const queue& other) requires is_copy_constructible_v<T> {
        cx::detail::adaptor::copy_sequence(c, other.c);
    }
    queue(const queue&) requires (!is_copy_constructible_v<T>) = delete;
    queue(queue&&) noexcept(is_nothrow_move_constructible_v<Container>) = default;
    queue& operator=(const queue& other) requires is_copy_constructible_v<T> {
        if (this != &other) { queue staged(other); swap(staged); }
        return *this;
    }
    queue& operator=(const queue&) requires (!is_copy_constructible_v<T>) = delete;
    queue& operator=(queue&&) noexcept(is_nothrow_move_assignable_v<Container>) = default;
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    explicit queue(const Alloc& alloc) : c(alloc) {}
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>
        && is_copy_constructible_v<T>)
    queue(const Container& values, const Alloc& alloc) : c(alloc) { cx::detail::adaptor::copy_sequence(c, values); }
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, Container&&, const Alloc&>)
    queue(Container&& values, const Alloc& alloc) : c(std::move(values), alloc) {}
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>
        && is_copy_constructible_v<T>)
    queue(const queue& other, const Alloc& alloc) : c(alloc) { cx::detail::adaptor::copy_sequence(c, other.c); }
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, Container&&, const Alloc&>)
    queue(queue&& other, const Alloc& alloc) : c(std::move(other.c), alloc) {}
    template<input_iterator It, sentinel_for<It> End, class Alloc>
        requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    queue(It first, End last, const Alloc& alloc) : c(alloc) { cx::detail::adaptor::append_sequence(c, first, last); }
    template<ranges::input_range R, class Alloc>
        requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    queue(from_range_t, R&& range, const Alloc& alloc) : queue(ranges::begin(range), ranges::end(range), alloc) {}

    [[nodiscard]] bool empty() const noexcept(noexcept(c.empty())) { return c.empty(); }
    size_type size() const noexcept(noexcept(c.size())) { return c.size(); }
    reference front() { if (empty()) cx::detail::adaptor::failure(); return c.front(); }
    const_reference front() const { if (empty()) cx::detail::adaptor::failure(); return c.front(); }
    reference back() { if (empty()) cx::detail::adaptor::failure(); return c.back(); }
    const_reference back() const { if (empty()) cx::detail::adaptor::failure(); return c.back(); }
    void push(const T& value) requires is_copy_constructible_v<T> { cx::detail::adaptor::append(c, value); }
    void push(T&& value) { cx::detail::adaptor::append(c, std::move(value)); }
    template<class... Args> decltype(auto) emplace(Args&&... args) {
        return cx::detail::adaptor::append(c, std::forward<Args>(args)...);
    }
    template<ranges::input_range R> void push_range(R&& range) {
        cx::detail::adaptor::append_sequence(c, ranges::begin(range), ranges::end(range));
    }
    void pop() { if (empty()) cx::detail::adaptor::failure(); c.pop_front(); }
    void swap(queue& other) noexcept(noexcept(c.swap(other.c))) { c.swap(other.c); }
    friend void swap(queue& a, queue& b) noexcept(noexcept(a.swap(b))) { a.swap(b); }
    friend bool operator==(const queue& a, const queue& b) requires requires { a.c == b.c; } { return a.c == b.c; }
    friend auto operator<=>(const queue& a, const queue& b) requires requires { a.c <=> b.c; } { return a.c <=> b.c; }
};
template<class Container> queue(Container) -> queue<typename Container::value_type, Container>;
template<input_iterator It, sentinel_for<It> End> queue(It, End) -> queue<iter_value_t<It>>;
template<ranges::input_range R> queue(from_range_t, R&&) -> queue<ranges::range_value_t<R>>;
template<class Container, class Alloc> queue(Container, Alloc) -> queue<typename Container::value_type, Container>;
template<input_iterator It, sentinel_for<It> End, class Alloc>
queue(It, End, Alloc) -> queue<iter_value_t<It>, deque<iter_value_t<It>, Alloc>>;
template<ranges::input_range R, class Alloc>
queue(from_range_t, R&&, Alloc) -> queue<ranges::range_value_t<R>, deque<ranges::range_value_t<R>, Alloc>>;
template<class T, class Container, class Alloc>
struct uses_allocator<queue<T, Container>, Alloc> : uses_allocator<Container, Alloc>::type {};
}
#endif

#include "priority_queue.hpp"

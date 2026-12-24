// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/stack.hpp is freestanding. Use <stack> in hosted programs."
#endif
#ifndef _GLIBCXX_STACK
#define _GLIBCXX_STACK 1
#include "container_adaptor.hpp"

namespace std {
template<class T, class Container = deque<T>>
class stack {
    static_assert(is_same_v<T, typename Container::value_type>, "stack value_type must match its container");
public:
    using container_type = Container;
    using value_type = typename Container::value_type;
    using reference = typename Container::reference;
    using const_reference = typename Container::const_reference;
    using size_type = typename Container::size_type;
protected:
    Container c;
public:
    stack() = default;
    explicit stack(const Container& values) requires is_copy_constructible_v<T> {
        cx::detail::adaptor::copy_sequence(c, values);
    }
    explicit stack(Container&& values) noexcept(is_nothrow_move_constructible_v<Container>) : c(std::move(values)) {}
    template<input_iterator It, sentinel_for<It> End>
    stack(It first, End last) { cx::detail::adaptor::append_sequence(c, first, last); }
    template<ranges::input_range R>
    stack(from_range_t, R&& range) : stack(ranges::begin(range), ranges::end(range)) {}
    stack(const stack& other) requires is_copy_constructible_v<T> {
        cx::detail::adaptor::copy_sequence(c, other.c);
    }
    stack(const stack&) requires (!is_copy_constructible_v<T>) = delete;
    stack(stack&&) noexcept(is_nothrow_move_constructible_v<Container>) = default;
    stack& operator=(const stack& other) requires is_copy_constructible_v<T> {
        if (this != &other) { stack staged(other); swap(staged); }
        return *this;
    }
    stack& operator=(const stack&) requires (!is_copy_constructible_v<T>) = delete;
    stack& operator=(stack&&) noexcept(is_nothrow_move_assignable_v<Container>) = default;
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    explicit stack(const Alloc& alloc) : c(alloc) {}
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>
        && is_copy_constructible_v<T>)
    stack(const Container& values, const Alloc& alloc) : c(alloc) { cx::detail::adaptor::copy_sequence(c, values); }
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, Container&&, const Alloc&>)
    stack(Container&& values, const Alloc& alloc) : c(std::move(values), alloc) {}
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>
        && is_copy_constructible_v<T>)
    stack(const stack& other, const Alloc& alloc) : c(alloc) { cx::detail::adaptor::copy_sequence(c, other.c); }
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, Container&&, const Alloc&>)
    stack(stack&& other, const Alloc& alloc) : c(std::move(other.c), alloc) {}
    template<input_iterator It, sentinel_for<It> End, class Alloc>
        requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    stack(It first, End last, const Alloc& alloc) : c(alloc) { cx::detail::adaptor::append_sequence(c, first, last); }
    template<ranges::input_range R, class Alloc>
        requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    stack(from_range_t, R&& range, const Alloc& alloc) : stack(ranges::begin(range), ranges::end(range), alloc) {}

    [[nodiscard]] bool empty() const noexcept(noexcept(c.empty())) { return c.empty(); }
    size_type size() const noexcept(noexcept(c.size())) { return c.size(); }
    reference top() { if (empty()) cx::detail::adaptor::failure(); return c.back(); }
    const_reference top() const { if (empty()) cx::detail::adaptor::failure(); return c.back(); }
    void push(const T& value) requires is_copy_constructible_v<T> { cx::detail::adaptor::append(c, value); }
    void push(T&& value) { cx::detail::adaptor::append(c, std::move(value)); }
    template<class... Args> decltype(auto) emplace(Args&&... args) {
        return cx::detail::adaptor::append(c, std::forward<Args>(args)...);
    }
    template<ranges::input_range R> void push_range(R&& range) {
        cx::detail::adaptor::append_sequence(c, ranges::begin(range), ranges::end(range));
    }
    void pop() { if (empty()) cx::detail::adaptor::failure(); c.pop_back(); }
    void swap(stack& other) noexcept(noexcept(c.swap(other.c))) { c.swap(other.c); }
    friend void swap(stack& a, stack& b) noexcept(noexcept(a.swap(b))) { a.swap(b); }
    friend bool operator==(const stack& a, const stack& b) requires requires { a.c == b.c; } { return a.c == b.c; }
    friend auto operator<=>(const stack& a, const stack& b) requires requires { a.c <=> b.c; } { return a.c <=> b.c; }
};
template<class Container> stack(Container) -> stack<typename Container::value_type, Container>;
template<input_iterator It, sentinel_for<It> End> stack(It, End) -> stack<iter_value_t<It>>;
template<ranges::input_range R> stack(from_range_t, R&&) -> stack<ranges::range_value_t<R>>;
template<class Container, class Alloc> stack(Container, Alloc) -> stack<typename Container::value_type, Container>;
template<input_iterator It, sentinel_for<It> End, class Alloc>
stack(It, End, Alloc) -> stack<iter_value_t<It>, deque<iter_value_t<It>, Alloc>>;
template<ranges::input_range R, class Alloc>
stack(from_range_t, R&&, Alloc) -> stack<ranges::range_value_t<R>, deque<ranges::range_value_t<R>, Alloc>>;
template<class T, class Container, class Alloc>
struct uses_allocator<stack<T, Container>, Alloc> : uses_allocator<Container, Alloc>::type {};
}
#endif

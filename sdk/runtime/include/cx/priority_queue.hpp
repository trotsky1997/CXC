// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/priority_queue.hpp is freestanding. Use <queue> in hosted programs."
#endif
#include "container_adaptor.hpp"

namespace std {
template<class T, class Container = vector<T>, class Compare = less<typename Container::value_type>>
class priority_queue {
    static_assert(is_same_v<T, typename Container::value_type>, "priority_queue value_type must match its container");
    static_assert(cx::detail::adaptor::relocatable<T>,
        "self priority_queue requires nothrow element move and destruction");
public:
    using container_type = Container;
    using value_compare = Compare;
    using value_type = typename Container::value_type;
    using size_type = typename Container::size_type;
    using reference = typename Container::reference;
    using const_reference = typename Container::const_reference;
protected:
    Container c;
    Compare comp{};
private:
    void build_heap() {
        cx::detail::adaptor::heap_mutation guard{&c};
        std::make_heap(c.begin(), c.end(), comp);
        guard.commit();
    }
    template<class It, class End> void build_range(It first, End last) {
        cx::detail::adaptor::append_sequence(c, first, last);
        build_heap();
    }
    struct move_parts { Container values; Compare compare; };
    static move_parts take(priority_queue& other) {
        cx::detail::adaptor::heap_mutation guard{&other.c};
        Compare comparison(other.comp);
        Container contents(std::move(other.c));
        // Inline containers keep moved-from elements; their arbitrary values
        // need not still satisfy a heap. Leave a defined empty source instead.
        other.c.clear();
        guard.commit();
        return {std::move(contents), std::move(comparison)};
    }
    template<class Alloc> static move_parts take(priority_queue& other, const Alloc& alloc) {
        cx::detail::adaptor::heap_mutation guard{&other.c};
        Compare comparison(other.comp);
        Container contents(std::move(other.c), alloc);
        other.c.clear();
        guard.commit();
        return {std::move(contents), std::move(comparison)};
    }
    explicit priority_queue(move_parts&& parts) : c(std::move(parts.values)), comp(std::move(parts.compare)) {}
    template<class... Args> void append_heap(Args&&... args) {
        T staged(std::forward<Args>(args)...);
        cx::detail::adaptor::heap_mutation guard{&c};
        c.emplace_back(std::move(staged));
        std::push_heap(c.begin(), c.end(), comp);
        guard.commit();
    }
public:
    priority_queue() = default;
    explicit priority_queue(const Compare& compare) : comp(compare) {}
    priority_queue(const Compare& compare, const Container& values) requires is_copy_constructible_v<T>
        : comp(compare) {
        cx::detail::adaptor::copy_sequence(c, values);
        build_heap();
    }
    priority_queue(const Compare& compare, Container&& values) : c(std::move(values)), comp(compare) { build_heap(); }
    template<input_iterator It, sentinel_for<It> End>
    priority_queue(It first, End last, const Compare& compare = Compare()) : comp(compare) { build_range(first, last); }
    template<input_iterator It, sentinel_for<It> End>
    priority_queue(It first, End last, const Compare& compare, const Container& values)
        requires is_copy_constructible_v<T> : comp(compare) {
        cx::detail::adaptor::copy_sequence(c, values);
        build_range(first, last);
    }
    template<input_iterator It, sentinel_for<It> End>
    priority_queue(It first, End last, const Compare& compare, Container&& values)
        : c(std::move(values)), comp(compare) { build_range(first, last); }
    template<ranges::input_range R>
    priority_queue(from_range_t, R&& range, const Compare& compare = Compare()) : comp(compare) {
        build_range(ranges::begin(range), ranges::end(range));
    }
    priority_queue(const priority_queue& other) requires is_copy_constructible_v<T> : comp(other.comp) {
        cx::detail::adaptor::copy_sequence(c, other.c);
    }
    priority_queue(const priority_queue&) requires (!is_copy_constructible_v<T>) = delete;
    priority_queue(priority_queue&& other) : priority_queue(take(other)) {}
    priority_queue& operator=(const priority_queue& other) requires is_copy_constructible_v<T> {
        if (this != &other) { priority_queue staged(other); swap(staged); }
        return *this;
    }
    priority_queue& operator=(const priority_queue&) requires (!is_copy_constructible_v<T>) = delete;
    priority_queue& operator=(priority_queue&& other) {
        if (this != &other) { priority_queue staged(std::move(other)); swap(staged); }
        return *this;
    }
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    explicit priority_queue(const Alloc& alloc) : c(alloc) {}
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    priority_queue(const Compare& compare, const Alloc& alloc) : c(alloc), comp(compare) {}
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>
        && is_copy_constructible_v<T>)
    priority_queue(const Compare& compare, const Container& values, const Alloc& alloc) : c(alloc), comp(compare) {
        cx::detail::adaptor::copy_sequence(c, values); build_heap();
    }
    template<class Alloc> requires (uses_allocator_v<Container, Alloc>
        && is_constructible_v<Container, Container&&, const Alloc&>)
    priority_queue(const Compare& compare, Container&& values, const Alloc& alloc)
        : c(std::move(values), alloc), comp(compare) { build_heap(); }
    template<class Alloc> requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>
        && is_copy_constructible_v<T>)
    priority_queue(const priority_queue& other, const Alloc& alloc) : c(alloc), comp(other.comp) {
        cx::detail::adaptor::copy_sequence(c, other.c);
    }
    template<class Alloc> requires (uses_allocator_v<Container, Alloc>
        && is_constructible_v<Container, Container&&, const Alloc&>)
    priority_queue(priority_queue&& other, const Alloc& alloc) : priority_queue(take(other, alloc)) {}
    template<input_iterator It, sentinel_for<It> End, class Alloc>
        requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    priority_queue(It first, End last, const Alloc& alloc) : c(alloc) { build_range(first, last); }
    template<input_iterator It, sentinel_for<It> End, class Alloc>
        requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    priority_queue(It first, End last, const Compare& compare, const Alloc& alloc) : c(alloc), comp(compare) {
        build_range(first, last);
    }
    template<ranges::input_range R, class Alloc>
        requires (uses_allocator_v<Container, Alloc> && is_constructible_v<Container, const Alloc&>)
    priority_queue(from_range_t, R&& range, const Compare& compare, const Alloc& alloc) : c(alloc), comp(compare) {
        build_range(ranges::begin(range), ranges::end(range));
    }

    [[nodiscard]] bool empty() const noexcept(noexcept(c.empty())) { return c.empty(); }
    size_type size() const noexcept(noexcept(c.size())) { return c.size(); }
    const_reference top() const { if (empty()) cx::detail::adaptor::failure(); return c.front(); }
    void push(const T& value) requires is_copy_constructible_v<T> { append_heap(value); }
    void push(T&& value) { append_heap(std::move(value)); }
    template<class... Args> void emplace(Args&&... args) { append_heap(std::forward<Args>(args)...); }
    template<ranges::input_range R> void push_range(R&& range) {
        cx::detail::adaptor::heap_mutation guard{&c};
        cx::detail::adaptor::append_sequence(c, ranges::begin(range), ranges::end(range));
        std::make_heap(c.begin(), c.end(), comp);
        guard.commit();
    }
    void pop() {
        if (empty()) cx::detail::adaptor::failure();
        cx::detail::adaptor::heap_mutation guard{&c};
        std::pop_heap(c.begin(), c.end(), comp);
        c.pop_back();
        guard.commit();
    }
    void swap(priority_queue& other) noexcept(is_nothrow_swappable_v<Compare> && noexcept(c.swap(other.c))) {
        if (this == &other) return;
        cx::detail::adaptor::heap_mutation guard{&c, &other.c};
        using std::swap; swap(comp, other.comp); c.swap(other.c);
        guard.commit();
    }
    friend void swap(priority_queue& a, priority_queue& b) noexcept(noexcept(a.swap(b))) { a.swap(b); }
};
template<class Compare, class Container>
priority_queue(Compare, Container) -> priority_queue<typename Container::value_type, Container, Compare>;
template<input_iterator It, sentinel_for<It> End, class Compare = less<iter_value_t<It>>>
priority_queue(It, End, Compare = Compare()) -> priority_queue<iter_value_t<It>, vector<iter_value_t<It>>, Compare>;
template<input_iterator It, sentinel_for<It> End, class Compare, class Container>
priority_queue(It, End, Compare, Container) -> priority_queue<typename Container::value_type, Container, Compare>;
template<ranges::input_range R, class Compare = less<ranges::range_value_t<R>>>
priority_queue(from_range_t, R&&, Compare = Compare()) -> priority_queue<ranges::range_value_t<R>, vector<ranges::range_value_t<R>>, Compare>;
template<class T, class Container, class Compare, class Alloc>
struct uses_allocator<priority_queue<T, Container, Compare>, Alloc> : uses_allocator<Container, Alloc>::type {};
}

// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/list.hpp is freestanding. Use <list> in hosted programs."
#endif
#ifndef _GLIBCXX_LIST
#define _GLIBCXX_LIST 1
#include "linked_container.hpp"
#ifdef CX_NATIVE_SELECTED_LIST
#include <algorithm>
#include <functional>
#include <initializer_list>
#endif

namespace std {
template<class T, class Allocator = allocator<T>>
class list {
    static_assert(is_same_v<Allocator, allocator<T>>, "self list supports std::allocator");
    static_assert(is_object_v<T> && !is_array_v<T> && is_same_v<T, remove_cv_t<T>>
        && is_nothrow_destructible_v<T>, "list needs an unqualified object with noexcept destruction");
#ifdef CX_NATIVE_SELECTED_LIST
    static_assert(alignof(T) <= 16, "selected list element exceeds allocator alignment");
#endif
    struct node_base { node_base* previous; node_base* next; bool value; };
    struct node : node_base {
        T item;
        template<class... Args> explicit node(Args&&... args)
            : node_base{nullptr, nullptr, true}, item(std::forward<Args>(args)...) {}
    };
    node_base root_;
    size_t size_ = 0;
    static T& value(node_base* position) noexcept { return static_cast<node*>(position)->item; }
    static const T& value(const node_base* position) noexcept { return static_cast<const node*>(position)->item; }
    void room(size_t count) const { if (count > max_size() - size_) cx::detail::linked::failure(); }
    static void transfer(node_base* position, node_base* first, node_base* last) noexcept {
        auto* previous = first->previous;
        auto* following = last->next;
        previous->next = following; following->previous = previous;
        first->previous = position->previous;
        position->previous->next = first;
        last->next = position; position->previous = last;
    }
    void take(list& other) noexcept {
        if (!other.size_) return;
        root_.next = other.root_.next; root_.previous = other.root_.previous;
        root_.next->previous = &root_; root_.previous->next = &root_;
        size_ = std::exchange(other.size_, 0);
        other.root_.next = other.root_.previous = &other.root_;
    }
    template<bool ReadOnly> class cursor {
        friend class list;
        template<bool> friend class cursor;
        node_base* position_ = nullptr;
        explicit cursor(node_base* position) noexcept : position_(position) {}
    public:
        using iterator_category = bidirectional_iterator_tag;
        using iterator_concept = bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = ptrdiff_t;
        using reference = conditional_t<ReadOnly, const T&, T&>;
        using pointer = conditional_t<ReadOnly, const T*, T*>;
        cursor() = default;
        template<bool Other> requires (ReadOnly && !Other)
        cursor(const cursor<Other>& other) noexcept : position_(other.position_) {}
        reference operator*() const noexcept {
            if (!position_ || !position_->value) cx::detail::linked::failure();
            return value(position_);
        }
        pointer operator->() const noexcept { return std::addressof(**this); }
        cursor& operator++() noexcept {
            if (!position_ || !position_->value) cx::detail::linked::failure();
            position_ = position_->next; return *this;
        }
        cursor operator++(int) noexcept { auto old = *this; ++*this; return old; }
        cursor& operator--() noexcept {
            if (!position_ || !position_->previous->value) cx::detail::linked::failure();
            position_ = position_->previous; return *this;
        }
        cursor operator--(int) noexcept { auto old = *this; --*this; return old; }
        template<bool Other> bool operator==(const cursor<Other>& other) const noexcept { return position_ == other.position_; }
    };
public:
    using value_type = T;
    using allocator_type = Allocator;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = typename allocator_traits<Allocator>::pointer;
    using const_pointer = typename allocator_traits<Allocator>::const_pointer;
    using iterator = cursor<false>;
    using const_iterator = cursor<true>;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    list() noexcept : root_{&root_, &root_, false} {}
    explicit list(const Allocator&) noexcept : list() {}
    explicit list(size_type count, const Allocator& = Allocator()) requires is_default_constructible_v<T> : list() {
        room(count); list staged;
        while (count--) staged.emplace_back();
        take(staged);
    }
    list(size_type count, const T& item, const Allocator& = Allocator()) requires is_copy_constructible_v<T> : list() {
        insert(end(), count, item);
    }
#ifdef CX_NATIVE_SELECTED_LIST
    template<class It, class End> requires requires(It i, End e) { *i; ++i; i != e; }
#else
    template<input_iterator It, sentinel_for<It> End>
#endif
    list(It first, End last, const Allocator& = Allocator()) : list() { insert(end(), first, last); }
#ifndef CX_NATIVE_SELECTED_LIST
    template<ranges::input_range R>
    list(from_range_t, R&& range, const Allocator& = Allocator()) : list(ranges::begin(range), ranges::end(range)) {}
#endif
    list(initializer_list<T> values, const Allocator& alloc = Allocator()) requires is_copy_constructible_v<T>
        : list(values.begin(), values.end(), alloc) {}
    list(const list& other) requires is_copy_constructible_v<T> : list(other.begin(), other.end()) {}
    list(const list&) requires (!is_copy_constructible_v<T>) = delete;
    list(list&& other) noexcept : list() { take(other); }
    list(const list& other, const Allocator&) requires is_copy_constructible_v<T> : list(other) {}
    list(list&& other, const Allocator&) noexcept : list(std::move(other)) {}
    ~list() { clear(); }
    list& operator=(const list& other) requires is_copy_constructible_v<T> {
        if (this != &other) { list staged(other); swap(staged); } return *this;
    }
    list& operator=(const list&) requires (!is_copy_constructible_v<T>) = delete;
    list& operator=(list&& other) noexcept {
        if (this != &other) { clear(); take(other); } return *this;
    }
    list& operator=(initializer_list<T> values) requires is_copy_constructible_v<T> { assign(values); return *this; }
    allocator_type get_allocator() const noexcept { return {}; }

    iterator begin() noexcept { return iterator(root_.next); }
    const_iterator begin() const noexcept { return const_iterator(root_.next); }
    const_iterator cbegin() const noexcept { return begin(); }
    iterator end() noexcept { return iterator(&root_); }
    const_iterator end() const noexcept { return const_iterator(const_cast<node_base*>(&root_)); }
    const_iterator cend() const noexcept { return end(); }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    const_reverse_iterator crbegin() const noexcept { return const_reverse_iterator(end()); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    const_reverse_iterator crend() const noexcept { return const_reverse_iterator(begin()); }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    size_type size() const noexcept { return size_; }
    size_type max_size() const noexcept { return cx::detail::linked::max_nodes<node>(); }
    reference front() { if (empty()) cx::detail::linked::failure(); return value(root_.next); }
    const_reference front() const { if (empty()) cx::detail::linked::failure(); return value(root_.next); }
    reference back() { if (empty()) cx::detail::linked::failure(); return value(root_.previous); }
    const_reference back() const { if (empty()) cx::detail::linked::failure(); return value(root_.previous); }

    template<class... Args> iterator emplace(const_iterator position, Args&&... args) {
        if (!position.position_) cx::detail::linked::failure();
        room(1);
        auto* created = cx::detail::linked::create<node>(std::forward<Args>(args)...);
        auto* next = position.position_;
        created->previous = next->previous; created->next = next;
        next->previous->next = created; next->previous = created;
        ++size_; return iterator(created);
    }
    template<class... Args> reference emplace_back(Args&&... args) { return *emplace(end(), std::forward<Args>(args)...); }
    template<class... Args> reference emplace_front(Args&&... args) { return *emplace(begin(), std::forward<Args>(args)...); }
    void push_back(const T& item) requires is_copy_constructible_v<T> { emplace_back(item); }
    void push_back(T&& item) requires is_move_constructible_v<T> { emplace_back(std::move(item)); }
    void push_front(const T& item) requires is_copy_constructible_v<T> { emplace_front(item); }
    void push_front(T&& item) requires is_move_constructible_v<T> { emplace_front(std::move(item)); }
    iterator insert(const_iterator position, const T& item) requires is_copy_constructible_v<T> { return emplace(position, item); }
    iterator insert(const_iterator position, T&& item) requires is_move_constructible_v<T> { return emplace(position, std::move(item)); }
    iterator insert(const_iterator position, size_type count, const T& item) requires is_copy_constructible_v<T> {
        if (!position.position_) cx::detail::linked::failure();
        room(count); list staged;
        while (count--) staged.emplace_back(item);
        if (staged.empty()) return iterator(position.position_);
        auto first = staged.begin(); splice(position, staged); return first;
    }
#ifdef CX_NATIVE_SELECTED_LIST
    template<class It, class End> requires requires(It i, End e) { *i; ++i; i != e; }
#else
    template<input_iterator It, sentinel_for<It> End>
#endif
    iterator insert(const_iterator position, It first, End last) {
        if (!position.position_) cx::detail::linked::failure();
        list staged;
        for (; first != last; ++first) { if (staged.size_ == max_size() - size_) cx::detail::linked::failure(); staged.emplace_back(*first); }
        if (staged.empty()) return iterator(position.position_);
        auto result = staged.begin(); splice(position, staged); return result;
    }
    iterator insert(const_iterator position, initializer_list<T> values) requires is_copy_constructible_v<T> {
        return insert(position, values.begin(), values.end());
    }
#ifndef CX_NATIVE_SELECTED_LIST
    template<ranges::input_range R> iterator insert_range(const_iterator position, R&& range) {
        return insert(position, ranges::begin(range), ranges::end(range));
    }
    template<ranges::input_range R> void append_range(R&& range) { insert_range(end(), std::forward<R>(range)); }
    template<ranges::input_range R> void prepend_range(R&& range) { insert_range(begin(), std::forward<R>(range)); }
#endif
    iterator erase(const_iterator position) noexcept {
        auto* removed = position.position_;
        if (!removed || !removed->value) cx::detail::linked::failure();
        auto* next = removed->next;
        removed->previous->next = next; next->previous = removed->previous;
        --size_; cx::detail::linked::destroy(static_cast<node*>(removed)); return iterator(next);
    }
    iterator erase(const_iterator first, const_iterator last) noexcept {
        while (first != last) first = erase(first);
        return iterator(last.position_);
    }
    void pop_front() noexcept { if (empty()) cx::detail::linked::failure(); erase(begin()); }
    void pop_back() noexcept { if (empty()) cx::detail::linked::failure(); erase(iterator(root_.previous)); }
    void clear() noexcept {
        while (size_) pop_back();
    }
    void resize(size_type count) requires is_default_constructible_v<T> {
        if (count <= size_) { while (size_ > count) pop_back(); return; }
        room(count - size_); list staged(count - size_); splice(end(), staged);
    }
    void resize(size_type count, const T& item) requires is_copy_constructible_v<T> {
        if (count <= size_) { while (size_ > count) pop_back(); return; }
        insert(end(), count - size_, item);
    }
#ifdef CX_NATIVE_SELECTED_LIST
    template<class It, class End> requires requires(It i, End e) { *i; ++i; i != e; }
#else
    template<input_iterator It, sentinel_for<It> End>
#endif
    void assign(It first, End last) { list staged(first, last); swap(staged); }
    void assign(size_type count, const T& item) requires is_copy_constructible_v<T> { list staged(count, item); swap(staged); }
    void assign(initializer_list<T> values) requires is_copy_constructible_v<T> { assign(values.begin(), values.end()); }
#ifndef CX_NATIVE_SELECTED_LIST
    template<ranges::input_range R> void assign_range(R&& range) { assign(ranges::begin(range), ranges::end(range)); }
#endif
    void swap(list& other) noexcept {
        if (this == &other) return;
        list temporary; temporary.take(*this); take(other); other.take(temporary);
    }
    void splice(const_iterator position, list& other) noexcept {
        if (!position.position_) cx::detail::linked::failure();
        if (this == &other || other.empty()) return;
        room(other.size_);
        transfer(position.position_, other.root_.next, other.root_.previous);
        size_ += std::exchange(other.size_, 0);
    }
    void splice(const_iterator position, list&& other) noexcept { splice(position, other); }
    void splice(const_iterator position, list& other, const_iterator item) noexcept {
        auto* moving = item.position_;
        if (!position.position_ || !moving || !moving->value) cx::detail::linked::failure();
        if (this == &other && (position.position_ == moving || position.position_ == moving->next)) return;
        if (this != &other) { room(1); ++size_; --other.size_; }
        transfer(position.position_, moving, moving);
    }
    void splice(const_iterator position, list&& other, const_iterator item) noexcept { splice(position, other, item); }
    void splice(const_iterator position, list& other, const_iterator first, const_iterator last) noexcept {
        if (!position.position_ || !first.position_ || !last.position_) cx::detail::linked::failure();
        if (first == last || position == first || (this == &other && position == last)) return;
        size_type count = 0;
        for (auto* current = first.position_; current != last.position_; current = current->next) {
            if (!current->value || (this == &other && current == position.position_)) cx::detail::linked::failure();
            ++count;
        }
        if (this != &other) { room(count); size_ += count; other.size_ -= count; }
        transfer(position.position_, first.position_, last.position_->previous);
    }
    void splice(const_iterator position, list&& other, const_iterator first, const_iterator last) noexcept { splice(position, other, first, last); }
    void reverse() noexcept {
        auto* current = &root_;
        do { std::swap(current->next, current->previous); current = current->previous; } while (current != &root_);
    }
    template<class Compare> void sort(Compare compare) {
        if (size_ < 2) return;
        auto* current = root_.next->next;
        while (current != &root_) {
            auto* next = current->next;
            auto* position = root_.next;
            while (position != current && !compare(value(current), value(position))) position = position->next;
            if (position != current) transfer(position, current, current);
            current = next;
        }
    }
    void sort() { sort(std::less<T>{}); }
    template<class Compare> void merge(list& other, Compare compare) {
        if (this == &other) return;
        room(other.size_);
        auto position = begin();
        while (position != end() && !other.empty()) {
            if (compare(other.front(), *position)) splice(position, other, other.begin());
            else ++position;
        }
        splice(end(), other);
    }
    void merge(list& other) { merge(other, std::less<T>{}); }
    template<class Compare> void merge(list&& other, Compare compare) { merge(other, std::move(compare)); }
    void merge(list&& other) { merge(other); }
    template<class Predicate> size_type remove_if(Predicate predicate) {
        list removed;
        for (auto position = begin(); position != end();) {
            auto current = position++;
            if (predicate(*current)) removed.splice(removed.end(), *this, current);
        }
        return removed.size_;
    }
    size_type remove(const T& item) { return remove_if([&](const T& candidate) { return candidate == item; }); }
    template<class Predicate> size_type unique(Predicate equal) {
        size_type removed = 0;
        if (empty()) return removed;
        auto previous = begin(), current = previous;
        ++current;
        while (current != end()) {
            if (equal(*previous, *current)) { current = erase(current); ++removed; }
            else { previous = current; ++current; }
        }
        return removed;
    }
    size_type unique() { return unique(std::equal_to<T>{}); }
    friend bool operator==(const list& a, const list& b) requires requires(const T& item) { bool(item == item); } {
        return a.size_ == b.size_ && std::equal(a.begin(), a.end(), b.begin());
    }
#ifndef CX_NATIVE_SELECTED_LIST
    friend auto operator<=>(const list& a, const list& b)
        requires (requires(const T& item) { item <=> item; } || requires(const T& item) { bool(item < item); }) {
        return std::lexicographical_compare_three_way(a.begin(), a.end(), b.begin(), b.end(),
            [](const T& x, const T& y) { return cx::detail::linked::compare(x, y); });
    }
#endif
    friend void swap(list& a, list& b) noexcept { a.swap(b); }
};
#ifndef CX_NATIVE_SELECTED_LIST
template<input_iterator It, sentinel_for<It> End, class Alloc = allocator<iter_value_t<It>>>
list(It, End, Alloc = Alloc()) -> list<iter_value_t<It>, Alloc>;
template<ranges::input_range R, class Alloc = allocator<ranges::range_value_t<R>>>
list(from_range_t, R&&, Alloc = Alloc()) -> list<ranges::range_value_t<R>, Alloc>;
#endif
template<class T, class Alloc, class U = T> typename list<T, Alloc>::size_type erase(list<T, Alloc>& values, const U& item) {
    return values.remove_if([&](const T& candidate) { return candidate == item; });
}
template<class T, class Alloc, class Predicate> typename list<T, Alloc>::size_type erase_if(list<T, Alloc>& values, Predicate predicate) {
    return values.remove_if(std::move(predicate));
}
}
#endif

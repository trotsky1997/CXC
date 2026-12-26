// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/forward_list.hpp is freestanding. Use <forward_list> in hosted programs."
#endif
#ifndef _GLIBCXX_FORWARD_LIST
#define _GLIBCXX_FORWARD_LIST 1
#include "linked_container.hpp"

#ifdef CX_NATIVE_SELECTED_FORWARD_LIST
namespace cx::cli { template<class T> class StableAppend; }
#endif

namespace std {
template<class T, class Allocator = allocator<T>>
class forward_list {
#ifdef CX_NATIVE_SELECTED_FORWARD_LIST
    static_assert(cx::rt::is_same<Allocator,allocator<T>>::value,
                  "selected forward_list requires actual std::allocator<T>");
    static_assert(cx::rt::is_same<T,cx::rt::remove_cv_t<T>>::value &&
                  !cx::rt::native_unique_detail::array_type<T>::value &&
                  !cx::rt::is_reference<T>::value && !cx::rt::is_same<T,void>::value,
                  "selected forward_list requires unqualified nonarray object");
    static_assert(noexcept(cx::rt::declval<T&>().~T()),"selected element destruction must be nonthrowing");
    static_assert(alignof(T)<=16,"selected element alignment exceeds actual provider");
#else
    static_assert(is_same_v<Allocator, allocator<T>>, "self forward_list supports std::allocator");
    static_assert(is_object_v<T> && !is_array_v<T> && is_same_v<T, remove_cv_t<T>>
        && is_nothrow_destructible_v<T>, "forward_list needs an unqualified object with noexcept destruction");
#endif
    struct node_base { node_base* next; bool value; };
    struct node : node_base {
        T item;
        template<class... Args> explicit node(Args&&... args)
            : node_base{nullptr, true}, item(std::forward<Args>(args)...) {}
    };
    node_base before_{nullptr, false};
    size_t size_ = 0;
    static T& value(node_base* position) noexcept { return static_cast<node*>(position)->item; }
    static const T& value(const node_base* position) noexcept { return static_cast<const node*>(position)->item; }
    void room(size_t count) const { if (count > max_size() - size_) cx::detail::linked::failure(); }
    void take(forward_list& other) noexcept {
        before_.next = other.before_.next;
        size_ = other.size_;
        other.before_.next = nullptr;
        other.size_ = 0;
    }
    template<bool ReadOnly> class cursor {
        friend class forward_list;
        template<bool> friend class cursor;
        node_base* position_ = nullptr;
        explicit cursor(node_base* position) noexcept : position_(position) {}
    public:
        using iterator_category = forward_iterator_tag;
        using iterator_concept = forward_iterator_tag;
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
            if (!position_) cx::detail::linked::failure();
            position_ = position_->next; return *this;
        }
        cursor operator++(int) noexcept { auto old = *this; ++*this; return old; }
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

    forward_list() noexcept = default;
    explicit forward_list(const Allocator&) noexcept {}
#ifdef CX_NATIVE_SELECTED_FORWARD_LIST
    // Real staged copy: own all completed nodes until transfer. A
    // throwing element copy leaves the destination untouched.
    forward_list(const forward_list& other) requires requires(const T& x) { T(x); } {
        forward_list staged;
        auto tail = staged.before_begin();
        for (auto i=other.begin();i!=other.end();++i)
            tail=staged.emplace_after(tail,*i);
        take(staged);
    }
    forward_list(const forward_list&) requires (!requires(const T& x) { T(x); }) = delete;
    forward_list(forward_list&& other) noexcept { take(other); }
    ~forward_list() noexcept { clear(); }
    forward_list& operator=(const forward_list& other) requires requires(const T& x) { T(x); } {
        if(this!=&other) { forward_list staged(other); clear(); take(staged); }
        return *this;
    }
    forward_list& operator=(const forward_list&) requires (!requires(const T& x) { T(x); }) = delete;
    forward_list& operator=(forward_list&& other) noexcept {
        if(this!=&other) { clear(); take(other); }
        return *this;
    }
#else
    explicit forward_list(size_type count, const Allocator& = Allocator()) requires is_default_constructible_v<T> {
        room(count); forward_list staged; auto position = staged.before_begin();
        while (count--) position = staged.emplace_after(position);
        take(staged);
    }
    forward_list(size_type count, const T& item, const Allocator& = Allocator()) requires is_copy_constructible_v<T> {
        insert_after(before_begin(), count, item);
    }
    template<input_iterator It, sentinel_for<It> End>
    forward_list(It first, End last, const Allocator& = Allocator()) { insert_after(before_begin(), first, last); }
    template<ranges::input_range R>
    forward_list(from_range_t, R&& range, const Allocator& = Allocator())
        : forward_list(ranges::begin(range), ranges::end(range)) {}
    forward_list(initializer_list<T> values, const Allocator& alloc = Allocator()) requires is_copy_constructible_v<T>
        : forward_list(values.begin(), values.end(), alloc) {}
    forward_list(const forward_list& other) requires is_copy_constructible_v<T> : forward_list(other.begin(), other.end()) {}
    forward_list(const forward_list&) requires (!is_copy_constructible_v<T>) = delete;
    forward_list(forward_list&& other) noexcept { take(other); }
    forward_list(const forward_list& other, const Allocator&) requires is_copy_constructible_v<T> : forward_list(other) {}
    forward_list(forward_list&& other, const Allocator&) noexcept : forward_list(std::move(other)) {}
    ~forward_list() { clear(); }
    forward_list& operator=(const forward_list& other) requires is_copy_constructible_v<T> {
        if (this != &other) { forward_list staged(other); swap(staged); } return *this;
    }
    forward_list& operator=(const forward_list&) requires (!is_copy_constructible_v<T>) = delete;
    forward_list& operator=(forward_list&& other) noexcept {
        if (this != &other) { clear(); take(other); } return *this;
    }
    forward_list& operator=(initializer_list<T> values) requires is_copy_constructible_v<T> { assign(values); return *this; }
#endif
    allocator_type get_allocator() const noexcept { return {}; }

    iterator before_begin() noexcept { return iterator(&before_); }
    const_iterator before_begin() const noexcept { return const_iterator(const_cast<node_base*>(&before_)); }
    const_iterator cbefore_begin() const noexcept { return before_begin(); }
    iterator begin() noexcept { return iterator(before_.next); }
    const_iterator begin() const noexcept { return const_iterator(before_.next); }
    const_iterator cbegin() const noexcept { return begin(); }
    iterator end() noexcept { return iterator(nullptr); }
    const_iterator end() const noexcept { return const_iterator(nullptr); }
    const_iterator cend() const noexcept { return end(); }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    size_type max_size() const noexcept { return cx::detail::linked::max_nodes<node>(); }
    reference front() { if (empty()) cx::detail::linked::failure(); return value(before_.next); }
    const_reference front() const { if (empty()) cx::detail::linked::failure(); return value(before_.next); }

#ifdef CX_NATIVE_SELECTED_FORWARD_LIST
private: // No public arbitrary-position mutation in this selected scope.
    // Integrated CLI declaration owner maintains its own live tail. It never
    // accepts an arbitrary caller iterator; grant only the matching T role.
    friend class ::cx::cli::StableAppend<T>;
#endif
    template<class... Args> iterator emplace_after(const_iterator position, Args&&... args) {
        if (!position.position_) cx::detail::linked::failure();
        room(1);
        auto* created = cx::detail::linked::create<node>(std::forward<Args>(args)...);
        created->next = position.position_->next;
        position.position_->next = created;
        ++size_; return iterator(created);
    }
#ifdef CX_NATIVE_SELECTED_FORWARD_LIST
public:
#endif
    template<class... Args> reference emplace_front(Args&&... args) { return *emplace_after(before_begin(), std::forward<Args>(args)...); }
#ifdef CX_NATIVE_SELECTED_FORWARD_LIST
    void push_front(const T& item) requires requires(const T& x) { T(x); } { emplace_front(item); }
    void push_front(T&& item) requires requires(T&& x) { T(std::move(x)); } { emplace_front(std::move(item)); }
private:
#else
    void push_front(const T& item) requires is_copy_constructible_v<T> { emplace_front(item); }
    void push_front(T&& item) requires is_move_constructible_v<T> { emplace_front(std::move(item)); }
    iterator insert_after(const_iterator position, const T& item) requires is_copy_constructible_v<T> { return emplace_after(position, item); }
    iterator insert_after(const_iterator position, T&& item) requires is_move_constructible_v<T> { return emplace_after(position, std::move(item)); }
    iterator insert_after(const_iterator position, size_type count, const T& item) requires is_copy_constructible_v<T> {
        if (!position.position_) cx::detail::linked::failure();
        room(count); forward_list staged; auto tail = staged.before_begin();
        while (count--) tail = staged.emplace_after(tail, item);
        if (staged.empty()) return iterator(position.position_);
        auto result = tail; splice_after(position, staged); return result;
    }
    template<input_iterator It, sentinel_for<It> End>
    iterator insert_after(const_iterator position, It first, End last) {
        if (!position.position_) cx::detail::linked::failure();
        forward_list staged; auto tail = staged.before_begin();
        for (; first != last; ++first) {
            if (staged.size_ == max_size() - size_) cx::detail::linked::failure();
            tail = staged.emplace_after(tail, *first);
        }
        if (staged.empty()) return iterator(position.position_);
        auto result = tail; splice_after(position, staged); return result;
    }
    iterator insert_after(const_iterator position, initializer_list<T> values) requires is_copy_constructible_v<T> {
        return insert_after(position, values.begin(), values.end());
    }
    template<ranges::input_range R> iterator insert_range_after(const_iterator position, R&& range) {
        return insert_after(position, ranges::begin(range), ranges::end(range));
    }
    template<ranges::input_range R> void prepend_range(R&& range) { insert_range_after(before_begin(), std::forward<R>(range)); }
#endif
    iterator erase_after(const_iterator position) noexcept {
        if (!position.position_ || !position.position_->next) cx::detail::linked::failure();
        auto* removed = position.position_->next;
        auto* next = removed->next;
        position.position_->next = next;
        --size_; cx::detail::linked::destroy(static_cast<node*>(removed)); return iterator(next);
    }
#ifndef CX_NATIVE_SELECTED_FORWARD_LIST
    iterator erase_after(const_iterator first, const_iterator last) noexcept {
        if (!first.position_) cx::detail::linked::failure();
        while (first.position_->next != last.position_) erase_after(first);
        return iterator(last.position_);
    }
#endif
#ifdef CX_NATIVE_SELECTED_FORWARD_LIST
public:
#endif
    void pop_front() noexcept { if (empty()) cx::detail::linked::failure(); erase_after(before_begin()); }
    void clear() noexcept { while (size_) pop_front(); }
#ifndef CX_NATIVE_SELECTED_FORWARD_LIST
    void resize(size_type count) requires is_default_constructible_v<T> {
        auto position = before_begin(); size_type retained = 0;
        while (retained < count && position.position_->next) { ++position; ++retained; }
        if (retained == count) { erase_after(position, end()); return; }
        room(count - retained); forward_list staged(count - retained); splice_after(position, staged);
    }
    void resize(size_type count, const T& item) requires is_copy_constructible_v<T> {
        auto position = before_begin(); size_type retained = 0;
        while (retained < count && position.position_->next) { ++position; ++retained; }
        if (retained == count) { erase_after(position, end()); return; }
        insert_after(position, count - retained, item);
    }
    template<input_iterator It, sentinel_for<It> End> void assign(It first, End last) { forward_list staged(first, last); swap(staged); }
    void assign(size_type count, const T& item) requires is_copy_constructible_v<T> { forward_list staged(count, item); swap(staged); }
    void assign(initializer_list<T> values) requires is_copy_constructible_v<T> { assign(values.begin(), values.end()); }
    template<ranges::input_range R> void assign_range(R&& range) { assign(ranges::begin(range), ranges::end(range)); }
    void swap(forward_list& other) noexcept {
        std::swap(before_.next, other.before_.next); std::swap(size_, other.size_);
    }
    void splice_after(const_iterator position, forward_list& other) noexcept {
        if (!position.position_) cx::detail::linked::failure();
        if (this == &other || other.empty()) return;
        room(other.size_);
        auto* tail = other.before_.next;
        while (tail->next) tail = tail->next;
        tail->next = position.position_->next;
        position.position_->next = std::exchange(other.before_.next, nullptr);
        size_ += std::exchange(other.size_, 0);
    }
    void splice_after(const_iterator position, forward_list&& other) noexcept { splice_after(position, other); }
    void splice_after(const_iterator position, forward_list& other, const_iterator before) noexcept {
        if (!position.position_ || !before.position_ || !before.position_->next) cx::detail::linked::failure();
        auto* moving = before.position_->next;
        if (this == &other && (position == before || position.position_ == moving)) return;
        if (this != &other) { room(1); ++size_; --other.size_; }
        before.position_->next = moving->next;
        moving->next = position.position_->next;
        position.position_->next = moving;
    }
    void splice_after(const_iterator position, forward_list&& other, const_iterator before) noexcept { splice_after(position, other, before); }
    void splice_after(const_iterator position, forward_list& other, const_iterator before, const_iterator last) noexcept {
        if (!position.position_ || !before.position_) cx::detail::linked::failure();
        auto* first = before.position_->next;
        if (first == last.position_ || (this == &other && position == before)) return;
        size_type count = 0; auto* tail = first;
        while (true) {
            if (!tail || (this == &other && tail == position.position_)) cx::detail::linked::failure();
            ++count;
            if (tail->next == last.position_) break;
            tail = tail->next;
        }
        if (this != &other) { room(count); size_ += count; other.size_ -= count; }
        before.position_->next = last.position_;
        tail->next = position.position_->next; position.position_->next = first;
    }
    void splice_after(const_iterator position, forward_list&& other, const_iterator before, const_iterator last) noexcept {
        splice_after(position, other, before, last);
    }
    void reverse() noexcept {
        node_base* previous = nullptr; auto* current = before_.next;
        while (current) { auto* next = current->next; current->next = previous; previous = current; current = next; }
        before_.next = previous;
    }
    template<class Compare> void sort(Compare compare) {
        if (size_ < 2) return;
        auto* previous = before_.next;
        while (auto* current = previous->next) {
            auto* position = &before_;
            while (position->next != current && !compare(value(current), value(position->next))) position = position->next;
            if (position == previous) previous = current;
            else {
                previous->next = current->next;
                current->next = position->next; position->next = current;
            }
        }
    }
    void sort() { sort(std::less<T>{}); }
    template<class Compare> void merge(forward_list& other, Compare compare) {
        if (this == &other) return;
        room(other.size_);
        auto previous = before_begin();
        while (previous.position_->next && !other.empty()) {
            if (compare(other.front(), value(previous.position_->next))) {
                splice_after(previous, other, other.before_begin()); ++previous;
            } else ++previous;
        }
        splice_after(previous, other);
    }
    void merge(forward_list& other) { merge(other, std::less<T>{}); }
    template<class Compare> void merge(forward_list&& other, Compare compare) { merge(other, std::move(compare)); }
    void merge(forward_list&& other) { merge(other); }
    template<class Predicate> size_type remove_if(Predicate predicate) {
        forward_list removed; auto tail = removed.before_begin(); auto previous = before_begin();
        while (previous.position_->next) {
            if (predicate(value(previous.position_->next))) {
                removed.splice_after(tail, *this, previous); ++tail;
            } else ++previous;
        }
        return removed.size_;
    }
    size_type remove(const T& item) { return remove_if([&](const T& candidate) { return candidate == item; }); }
    template<class Predicate> size_type unique(Predicate equal) {
        size_type removed = 0;
        auto* previous = before_.next;
        while (previous && previous->next) {
            if (equal(value(previous), value(previous->next))) { erase_after(iterator(previous)); ++removed; }
            else previous = previous->next;
        }
        return removed;
    }
    size_type unique() { return unique(std::equal_to<T>{}); }
    friend bool operator==(const forward_list& a, const forward_list& b) requires requires(const T& item) { bool(item == item); } {
        return a.size_ == b.size_ && std::equal(a.begin(), a.end(), b.begin());
    }
    friend auto operator<=>(const forward_list& a, const forward_list& b)
        requires (requires(const T& item) { item <=> item; } || requires(const T& item) { bool(item < item); }) {
        return std::lexicographical_compare_three_way(a.begin(), a.end(), b.begin(), b.end(),
            [](const T& x, const T& y) { return cx::detail::linked::compare(x, y); });
    }
    friend void swap(forward_list& a, forward_list& b) noexcept { a.swap(b); }
#endif
};
#ifndef CX_NATIVE_SELECTED_FORWARD_LIST
template<input_iterator It, sentinel_for<It> End, class Alloc = allocator<iter_value_t<It>>>
forward_list(It, End, Alloc = Alloc()) -> forward_list<iter_value_t<It>, Alloc>;
template<ranges::input_range R, class Alloc = allocator<ranges::range_value_t<R>>>
forward_list(from_range_t, R&&, Alloc = Alloc()) -> forward_list<ranges::range_value_t<R>, Alloc>;
template<class T, class Alloc, class U = T> typename forward_list<T, Alloc>::size_type erase(forward_list<T, Alloc>& values, const U& item) {
    return values.remove_if([&](const T& candidate) { return candidate == item; });
}
template<class T, class Alloc, class Predicate> typename forward_list<T, Alloc>::size_type erase_if(forward_list<T, Alloc>& values, Predicate predicate) {
    return values.remove_if(std::move(predicate));
}
#endif
}
#endif

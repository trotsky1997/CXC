// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/hive.hpp is freestanding; use <hive> when hosted"
#endif
#include "memory.hpp"
#include <cstddef>
#include <exception>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <type_traits>
#include <utility>

namespace std {
// Stable occupied slots form a doubly linked sequence. Blocks own storage;
// erasing a slot never relocates another element or changes its iterator.
template<class T, class Allocator = allocator<T>>
class hive {
    static_assert(is_same_v<Allocator, allocator<T>>, "native hive supports std::allocator");
    static_assert(is_object_v<T> && !is_array_v<T> && is_same_v<T, remove_cv_t<T>> &&
                  is_nothrow_destructible_v<T>, "hive needs an unqualified object with noexcept destruction");
    struct link { link* next = this; link* prev = this; };
    struct slot : link {
        alignas(T) unsigned char storage[sizeof(T)];
        bool live = false;
        T* raw() noexcept { return reinterpret_cast<T*>(storage); }
        T* value() noexcept { return launder(raw()); }
        const T* value() const noexcept { return launder(reinterpret_cast<const T*>(storage)); }
    };
    static constexpr size_t block_size_ = 16;
    struct block { block* next; slot slots[block_size_]; explicit block(block* n) noexcept : next(n) {} };
    link root_;
    block* blocks_ = nullptr;
    size_t size_ = 0, capacity_ = 0;

    [[noreturn]] static void invalid() noexcept { terminate(); }
    static block* make_block(block* next) {
        auto* p = allocator<block>{}.allocate(1);
        struct guard { block* p; ~guard() { if (p) allocator<block>{}.deallocate(p, 1); } } held{p};
        construct_at(p, next);
        held.p = nullptr;
        return p;
    }
    void add_block() {
        if (capacity_ > max_size() - block_size_) invalid();
        blocks_ = make_block(blocks_);
        capacity_ += block_size_;
    }
    slot* free_slot() {
        for (auto* b = blocks_; b; b = b->next)
            for (auto& item : b->slots) if (!item.live) return &item;
        add_block();
        return &blocks_->slots[0];
    }
    void release_blocks() noexcept {
        while (blocks_) {
            auto* next = blocks_->next;
            destroy_at(blocks_);
            allocator<block>{}.deallocate(blocks_, 1);
            blocks_ = next;
        }
        capacity_ = 0;
    }
    void take(hive& other) noexcept {
        blocks_ = exchange(other.blocks_, nullptr);
        size_ = exchange(other.size_, 0);
        capacity_ = exchange(other.capacity_, 0);
        if (size_) {
            root_.next = other.root_.next;
            root_.prev = other.root_.prev;
            root_.next->prev = &root_;
            root_.prev->next = &root_;
            other.root_.next = other.root_.prev = &other.root_;
        }
    }
    template<bool Const> class cursor {
        friend class hive;
        template<bool> friend class cursor;
        link* current_ = nullptr;
        explicit cursor(link* p) noexcept : current_(p) {}
    public:
        using iterator_category = bidirectional_iterator_tag;
        using iterator_concept = bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = ptrdiff_t;
        using reference = conditional_t<Const, const T&, T&>;
        using pointer = conditional_t<Const, const T*, T*>;
        cursor() = default;
        template<bool C = Const> requires C
        cursor(const cursor<false>& other) noexcept : current_(other.current_) {}
        reference operator*() const noexcept { return *static_cast<slot*>(current_)->value(); }
        pointer operator->() const noexcept { return addressof(operator*()); }
        cursor& operator++() noexcept { current_ = current_->next; return *this; }
        cursor operator++(int) noexcept { auto old = *this; ++*this; return old; }
        cursor& operator--() noexcept { current_ = current_->prev; return *this; }
        cursor operator--(int) noexcept { auto old = *this; --*this; return old; }
        template<bool C> bool operator==(const cursor<C>& other) const noexcept {
            return current_ == other.current_;
        }
    };
public:
    using value_type = T;
    using allocator_type = Allocator;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = cursor<false>;
    using const_iterator = cursor<true>;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    hive() noexcept = default;
    explicit hive(const Allocator&) noexcept {}
    template<input_iterator I, sentinel_for<I> S>
    hive(I first, S last, const Allocator& = {}) : hive() {
        hive staged;
        for (; first != last; ++first) staged.emplace(*first);
        take(staged);
    }
    hive(initializer_list<T> values, const Allocator& a = {}) : hive(values.begin(), values.end(), a) {}
    hive(const hive& other) requires is_copy_constructible_v<T> : hive(other.begin(), other.end()) {}
    hive(const hive&) requires (!is_copy_constructible_v<T>) = delete;
    hive(hive&& other) noexcept { take(other); }
    ~hive() { clear(); release_blocks(); }
    hive& operator=(const hive& other) requires is_copy_constructible_v<T> {
        if (this != &other) { hive staged(other); swap(staged); }
        return *this;
    }
    hive& operator=(const hive&) requires (!is_copy_constructible_v<T>) = delete;
    hive& operator=(hive&& other) noexcept {
        if (this != &other) { clear(); release_blocks(); take(other); }
        return *this;
    }
    hive& operator=(initializer_list<T> values) { hive staged(values); swap(staged); return *this; }
    allocator_type get_allocator() const noexcept { return {}; }
    bool empty() const noexcept { return size_ == 0; }
    size_type size() const noexcept { return size_; }
    size_type capacity() const noexcept { return capacity_; }
    size_type max_size() const noexcept { return size_t(numeric_limits<ptrdiff_t>::max()) / sizeof(slot); }
    iterator begin() noexcept { return iterator(root_.next); }
    const_iterator begin() const noexcept { return const_iterator(root_.next); }
    const_iterator cbegin() const noexcept { return begin(); }
    iterator end() noexcept { return iterator(&root_); }
    const_iterator end() const noexcept { return const_iterator(const_cast<link*>(&root_)); }
    const_iterator cend() const noexcept { return end(); }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    const_reverse_iterator crend() const noexcept { return rend(); }
    void reserve(size_type n) {
        if (n > max_size()) invalid();
        while (capacity_ < n) add_block();
    }
    template<class... Args> iterator emplace(Args&&... args) {
        if (size_ == max_size()) invalid();
        auto* s = free_slot();
        construct_at(s->raw(), forward<Args>(args)...);
        // Construction can fail before publication. The reusable slot stays
        // unoccupied and the existing sequence remains untouched.
        s->live = true;
        s->prev = root_.prev;
        s->next = &root_;
        root_.prev->next = s;
        root_.prev = s;
        ++size_;
        return iterator(s);
    }
    iterator insert(const T& value) requires is_copy_constructible_v<T> { return emplace(value); }
    iterator insert(T&& value) requires is_move_constructible_v<T> { return emplace(move(value)); }
    template<input_iterator I, sentinel_for<I> S> void insert(I first, S last) {
        for (; first != last; ++first) emplace(*first);
    }
    iterator erase(const_iterator position) noexcept {
        auto* p = position.current_;
        if (!p || p == &root_) invalid();
        auto* next = p->next;
        auto* s = static_cast<slot*>(p);
        p->prev->next = next;
        next->prev = p->prev;
        destroy_at(s->value());
        s->live = false;
        --size_;
        return iterator(next);
    }
    iterator erase(const_iterator first, const_iterator last) noexcept {
        while (first != last) first = erase(first);
        return iterator(last.current_);
    }
    void clear() noexcept {
        auto* p = root_.next;
        while (p != &root_) {
            auto* next = p->next;
            auto* s = static_cast<slot*>(p);
            destroy_at(s->value());
            s->live = false;
            p = next;
        }
        root_.next = root_.prev = &root_;
        size_ = 0;
    }
    void swap(hive& other) noexcept {
        if (this == &other) return;
        hive held(std::move(*this));
        take(other);
        other.take(held);
    }
    friend void swap(hive& a, hive& b) noexcept { a.swap(b); }
};
}

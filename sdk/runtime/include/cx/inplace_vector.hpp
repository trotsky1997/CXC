// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/inplace_vector.hpp is freestanding. Use <inplace_vector> in hosted programs."
#endif
#ifndef _GLIBCXX_INPLACE_VECTOR
#define _GLIBCXX_INPLACE_VECTOR 1

#include <algorithm>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <new>
#include <optional>
#include <type_traits>
#include <utility>
#include <bits/stl_construct.h>
#include "ranges.hpp"

namespace std {
template<class T, size_t N>
class inplace_vector {
    static_assert(N > 0);
    static_assert(is_object_v<T> && !is_array_v<T> && is_same_v<T, remove_cv_t<T>>,
        "inplace_vector requires an unqualified non-array object");
    static_assert(is_nothrow_move_constructible_v<T> && is_nothrow_move_assignable_v<T>
        && is_nothrow_destructible_v<T>,
        "self inplace_vector requires nothrow element move and destruction");
    static_assert(N <= size_t(numeric_limits<ptrdiff_t>::max()) / sizeof(T),
        "inplace_vector storage extent is not representable");
    // Starting the byte-array lifetime provides storage for an implicit T[N]
    // array; individual T lifetimes begin only in construct_at below.
    alignas(T) unsigned char storage_[N * sizeof(T)];
    size_t size_ = 0;

    [[noreturn]] static void failure() noexcept { std::terminate(); }
    T* slot(size_t index) noexcept { return reinterpret_cast<T*>(storage_ + index * sizeof(T)); }
    const T* slot(size_t index) const noexcept { return reinterpret_cast<const T*>(storage_ + index * sizeof(T)); }
    T& element(size_t index) noexcept { return *std::launder(slot(index)); }
    const T& element(size_t index) const noexcept { return *std::launder(slot(index)); }
    void truncate(size_t count) noexcept {
        while (size_ > count) { --size_; std::destroy_at(std::addressof(element(size_))); }
    }
    struct rollback {
        inplace_vector* owner;
        size_t old_size;
        bool complete = false;
        ~rollback() noexcept { if (!complete) owner->truncate(old_size); }
        void commit() noexcept { complete = true; }
    };
    void require_room(size_t count) const { if (count > N - size_) failure(); }
    size_t offset(const T* position, bool allow_end = true) const {
        const auto first = reinterpret_cast<__UINTPTR_TYPE__>(storage_);
        const auto address = reinterpret_cast<__UINTPTR_TYPE__>(position);
        if (address < first || address - first > size_ * sizeof(T)
            || (address - first) % sizeof(T)) failure();
        const auto index = static_cast<size_t>((address - first) / sizeof(T));
        if (!allow_end && index == size_) failure();
        return index;
    }
    // The supplied live objects are independent of this storage. Relocations
    // are no-throw, so no partially constructed gap can escape this operation.
    T* insert_buffer(size_t index, T* incoming, size_t count) noexcept {
        const auto previous = size_;
        if (!count) return data() + index;
        for (size_t i = previous; i > index; --i) {
            const auto source = i - 1, destination = source + count;
            if (destination >= previous) std::construct_at(slot(destination), std::move(element(source)));
            else element(destination) = std::move(element(source));
        }
        for (size_t i = 0; i < count; ++i) {
            const auto destination = index + i;
            if (destination >= previous) std::construct_at(slot(destination), std::move(incoming[i]));
            else element(destination) = std::move(incoming[i]);
        }
        size_ = previous + count;
        return data() + index;
    }

public:
    using value_type = T;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = T*;
    using const_iterator = const T*;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    inplace_vector() noexcept = default;
    explicit inplace_vector(size_type count) requires is_default_constructible_v<T> {
        if (count > N) failure();
        rollback guard{this, 0};
        while (size_ < count) unchecked_emplace_back();
        guard.commit();
    }
    inplace_vector(size_type count, const T& value) requires is_copy_constructible_v<T> {
        if (count > N) failure();
        rollback guard{this, 0};
        while (size_ < count) unchecked_emplace_back(value);
        guard.commit();
    }
    template<input_iterator It, sentinel_for<It> End>
    inplace_vector(It first, End last) {
        rollback guard{this, 0};
        for (; first != last; ++first) emplace_back(*first);
        guard.commit();
    }
    template<ranges::input_range R>
    inplace_vector(from_range_t, R&& range) : inplace_vector(ranges::begin(range), ranges::end(range)) {}
    inplace_vector(initializer_list<T> values) requires is_copy_constructible_v<T>
        : inplace_vector(values.begin(), values.end()) {}
    inplace_vector(const inplace_vector& other) requires is_copy_constructible_v<T> {
        rollback guard{this, 0};
        for (const auto& value : other) unchecked_emplace_back(value);
        guard.commit();
    }
    inplace_vector(const inplace_vector&) requires (!is_copy_constructible_v<T>) = delete;
    inplace_vector(inplace_vector&& other) noexcept {
        for (auto& value : other) unchecked_emplace_back(std::move(value));
    }
    ~inplace_vector() { clear(); }
    inplace_vector& operator=(const inplace_vector& other) requires is_copy_constructible_v<T> {
        if (this != &other) { inplace_vector staged(other); swap(staged); }
        return *this;
    }
    inplace_vector& operator=(const inplace_vector&) requires (!is_copy_constructible_v<T>) = delete;
    inplace_vector& operator=(inplace_vector&& other) noexcept {
        if (this != &other) {
            clear();
            for (auto& value : other) unchecked_emplace_back(std::move(value));
        }
        return *this;
    }
    inplace_vector& operator=(initializer_list<T> values) requires is_copy_constructible_v<T> {
        assign(values); return *this;
    }

    pointer data() noexcept { return size_ ? std::addressof(element(0)) : slot(0); }
    const_pointer data() const noexcept { return size_ ? std::addressof(element(0)) : slot(0); }
    iterator begin() noexcept { return data(); }
    const_iterator begin() const noexcept { return data(); }
    const_iterator cbegin() const noexcept { return data(); }
    iterator end() noexcept { return data() + size_; }
    const_iterator end() const noexcept { return data() + size_; }
    const_iterator cend() const noexcept { return data() + size_; }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    const_reverse_iterator crbegin() const noexcept { return const_reverse_iterator(end()); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    const_reverse_iterator crend() const noexcept { return const_reverse_iterator(begin()); }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    size_type size() const noexcept { return size_; }
    static constexpr size_type capacity() noexcept { return N; }
    static constexpr size_type max_size() noexcept { return N; }
    static void reserve(size_type count) { if (count > N) failure(); }
    static constexpr void shrink_to_fit() noexcept {}
    reference operator[](size_type index) noexcept { if (index >= size_) failure(); return element(index); }
    const_reference operator[](size_type index) const noexcept { if (index >= size_) failure(); return element(index); }
    reference at(size_type index) { return (*this)[index]; }
    const_reference at(size_type index) const { return (*this)[index]; }
    reference front() noexcept { return (*this)[0]; }
    const_reference front() const noexcept { return (*this)[0]; }
    reference back() noexcept { if (!size_) failure(); return element(size_ - 1); }
    const_reference back() const noexcept { if (!size_) failure(); return element(size_ - 1); }

    template<class... Args> requires is_constructible_v<T, Args...>
    reference unchecked_emplace_back(Args&&... args) {
        require_room(1);
        auto* result = std::construct_at(slot(size_), std::forward<Args>(args)...);
        ++size_;
        return *result;
    }
    reference unchecked_push_back(const T& value) requires is_copy_constructible_v<T> { return unchecked_emplace_back(value); }
    reference unchecked_push_back(T&& value) { return unchecked_emplace_back(std::move(value)); }
    template<class... Args> requires is_constructible_v<T, Args...>
    reference emplace_back(Args&&... args) { return unchecked_emplace_back(std::forward<Args>(args)...); }
    reference push_back(const T& value) requires is_copy_constructible_v<T> { return emplace_back(value); }
    reference push_back(T&& value) { return emplace_back(std::move(value)); }
    template<class... Args> requires is_constructible_v<T, Args...>
    optional<reference> try_emplace_back(Args&&... args) {
        if (size_ == N) return nullopt;
        return optional<reference>(in_place, unchecked_emplace_back(std::forward<Args>(args)...));
    }
    optional<reference> try_push_back(const T& value) requires is_copy_constructible_v<T> { return try_emplace_back(value); }
    optional<reference> try_push_back(T&& value) { return try_emplace_back(std::move(value)); }
    void pop_back() noexcept { if (!size_) failure(); truncate(size_ - 1); }
    void clear() noexcept { truncate(0); }
    void resize(size_type count) requires is_default_constructible_v<T> {
        if (count > N) failure();
        if (count <= size_) { truncate(count); return; }
        rollback guard{this, size_};
        while (size_ < count) unchecked_emplace_back();
        guard.commit();
    }
    void resize(size_type count, const T& value) requires is_copy_constructible_v<T> {
        if (count > N) failure();
        if (count <= size_) { truncate(count); return; }
        rollback guard{this, size_};
        while (size_ < count) unchecked_emplace_back(value);
        guard.commit();
    }
    template<class... Args> requires is_constructible_v<T, Args...>
    iterator emplace(const_iterator position, Args&&... args) {
        const auto index = offset(position);
        require_room(1);
        if (index == size_) { emplace_back(std::forward<Args>(args)...); return begin() + index; }
        T staged(std::forward<Args>(args)...);
        return insert_buffer(index, std::addressof(staged), 1);
    }
    iterator insert(const_iterator position, const T& value) requires is_copy_constructible_v<T> { return emplace(position, value); }
    iterator insert(const_iterator position, T&& value) { return emplace(position, std::move(value)); }
    iterator insert(const_iterator position, size_type count, const T& value) requires is_copy_constructible_v<T> {
        const auto index = offset(position);
        require_room(count);
        inplace_vector staged(count, value);
        return insert_buffer(index, staged.data(), staged.size());
    }
    template<input_iterator It, sentinel_for<It> End>
    iterator insert(const_iterator position, It first, End last) {
        const auto index = offset(position);
        inplace_vector staged;
        for (; first != last; ++first) {
            if (staged.size() == N - size_) failure();
            staged.unchecked_emplace_back(*first);
        }
        return insert_buffer(index, staged.data(), staged.size());
    }
    iterator insert(const_iterator position, initializer_list<T> values) requires is_copy_constructible_v<T> {
        return insert(position, values.begin(), values.end());
    }
    template<ranges::input_range R> iterator insert_range(const_iterator position, R&& range) {
        return insert(position, ranges::begin(range), ranges::end(range));
    }
    template<ranges::input_range R> void append_range(R&& range) {
        rollback guard{this, size_};
        for (auto&& value : range) emplace_back(std::forward<decltype(value)>(value));
        guard.commit();
    }
    iterator erase(const_iterator position) {
        const auto index = offset(position, false);
        return erase(begin() + index, begin() + index + 1);
    }
    iterator erase(const_iterator first, const_iterator last) {
        const auto from = offset(first), to = offset(last);
        if (to < from) failure();
        const auto count = to - from;
        if (!count) return begin() + from;
        for (size_type i = to; i < size_; ++i) element(i - count) = std::move(element(i));
        truncate(size_ - count);
        return begin() + from;
    }
    template<input_iterator It, sentinel_for<It> End> void assign(It first, End last) {
        inplace_vector staged(first, last); *this = std::move(staged);
    }
    template<ranges::input_range R> void assign_range(R&& range) { assign(ranges::begin(range), ranges::end(range)); }
    void assign(size_type count, const T& value) requires is_copy_constructible_v<T> {
        inplace_vector staged(count, value); *this = std::move(staged);
    }
    void assign(initializer_list<T> values) requires is_copy_constructible_v<T> { assign(values.begin(), values.end()); }
    void swap(inplace_vector& other) noexcept(is_nothrow_swappable_v<T>) {
        if (this == &other) return;
        const auto common = std::min(size_, other.size_);
        for (size_type i = 0; i < common; ++i) { using std::swap; swap(element(i), other.element(i)); }
        if (size_ < other.size_) {
            const auto previous = other.size_;
            for (size_type i = common; i < previous; ++i) unchecked_emplace_back(std::move(other.element(i)));
            other.truncate(common);
        } else {
            const auto previous = size_;
            for (size_type i = common; i < previous; ++i) other.unchecked_emplace_back(std::move(element(i)));
            truncate(common);
        }
    }
    friend bool operator==(const inplace_vector& a, const inplace_vector& b)
        requires requires(const T& value) { bool(value == value); } {
        if (a.size_ != b.size_) return false;
        for (size_type i = 0; i < a.size_; ++i) if (!(a.element(i) == b.element(i))) return false;
        return true;
    }
    friend void swap(inplace_vector& a, inplace_vector& b) noexcept(noexcept(a.swap(b))) { a.swap(b); }
};
}

#include "inplace_vector_zero.hpp"

namespace std {
template<class T, size_t N, class U> typename inplace_vector<T, N>::size_type
erase(inplace_vector<T, N>& values, const U& value) {
    if constexpr (N == 0) return 0;
    else {
        const auto previous = values.size();
        auto last = std::remove(values.begin(), values.end(), value);
        values.erase(last, values.end());
        return previous - values.size();
    }
}
template<class T, size_t N, class Predicate> typename inplace_vector<T, N>::size_type
erase_if(inplace_vector<T, N>& values, Predicate predicate) {
    if constexpr (N == 0) return 0;
    else {
        const auto previous = values.size();
        auto last = std::remove_if(values.begin(), values.end(), std::move(predicate));
        values.erase(last, values.end());
        return previous - values.size();
    }
}
}
#endif

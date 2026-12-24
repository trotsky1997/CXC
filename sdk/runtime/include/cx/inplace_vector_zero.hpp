// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "inplace_vector.hpp"

namespace std {
// No member storage, size field, element constructor or element destructor.
// Even a nonmovable T does not change zero-capacity triviality.
template<class T> class inplace_vector<T, 0> {
    static_assert(is_object_v<T> && !is_array_v<T> && is_same_v<T, remove_cv_t<T>>,
        "inplace_vector requires an unqualified non-array object");
    [[noreturn]] static void failure() noexcept { std::terminate(); }
    static constexpr void require_empty(const T* position) { if (position) failure(); }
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

    constexpr inplace_vector() noexcept = default;
    constexpr inplace_vector(const inplace_vector&) noexcept = default;
    constexpr inplace_vector(inplace_vector&&) noexcept = default;
    constexpr inplace_vector& operator=(const inplace_vector&) noexcept = default;
    constexpr inplace_vector& operator=(inplace_vector&&) noexcept = default;
    constexpr ~inplace_vector() = default;
    constexpr explicit inplace_vector(size_type count) { if (count) failure(); }
    constexpr inplace_vector(size_type count, const T&) { if (count) failure(); }
    template<input_iterator It, sentinel_for<It> End>
    constexpr inplace_vector(It first, End last) { if (first != last) failure(); }
    template<ranges::input_range R>
    constexpr inplace_vector(from_range_t, R&& range) : inplace_vector(ranges::begin(range), ranges::end(range)) {}
    constexpr inplace_vector(initializer_list<T> values) { if (values.size()) failure(); }
    constexpr inplace_vector& operator=(initializer_list<T> values) { assign(values); return *this; }

    constexpr pointer data() noexcept { return nullptr; }
    constexpr const_pointer data() const noexcept { return nullptr; }
    constexpr iterator begin() noexcept { return nullptr; }
    constexpr const_iterator begin() const noexcept { return nullptr; }
    constexpr const_iterator cbegin() const noexcept { return nullptr; }
    constexpr iterator end() noexcept { return nullptr; }
    constexpr const_iterator end() const noexcept { return nullptr; }
    constexpr const_iterator cend() const noexcept { return nullptr; }
    constexpr reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    constexpr const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    constexpr const_reverse_iterator crbegin() const noexcept { return const_reverse_iterator(end()); }
    constexpr reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    constexpr const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    constexpr const_reverse_iterator crend() const noexcept { return const_reverse_iterator(begin()); }
    [[nodiscard]] constexpr bool empty() const noexcept { return true; }
    static constexpr size_type size() noexcept { return 0; }
    static constexpr size_type capacity() noexcept { return 0; }
    static constexpr size_type max_size() noexcept { return 0; }
    static constexpr void reserve(size_type count) { if (count) failure(); }
    static constexpr void shrink_to_fit() noexcept {}
    constexpr reference operator[](size_type) noexcept { failure(); }
    constexpr const_reference operator[](size_type) const noexcept { failure(); }
    constexpr reference at(size_type) { failure(); }
    constexpr const_reference at(size_type) const { failure(); }
    constexpr reference front() noexcept { failure(); }
    constexpr const_reference front() const noexcept { failure(); }
    constexpr reference back() noexcept { failure(); }
    constexpr const_reference back() const noexcept { failure(); }
    template<class... Args> requires is_constructible_v<T, Args...>
    constexpr reference unchecked_emplace_back(Args&&...) { failure(); }
    constexpr reference unchecked_push_back(const T&) { failure(); }
    constexpr reference unchecked_push_back(T&&) { failure(); }
    template<class... Args> requires is_constructible_v<T, Args...>
    constexpr reference emplace_back(Args&&...) { failure(); }
    constexpr reference push_back(const T&) { failure(); }
    constexpr reference push_back(T&&) { failure(); }
    template<class... Args> requires is_constructible_v<T, Args...>
    constexpr optional<reference> try_emplace_back(Args&&...) noexcept { return nullopt; }
    constexpr optional<reference> try_push_back(const T&) noexcept { return nullopt; }
    constexpr optional<reference> try_push_back(T&&) noexcept { return nullopt; }
    constexpr void pop_back() noexcept { failure(); }
    constexpr void clear() noexcept {}
    constexpr void resize(size_type count) { if (count) failure(); }
    constexpr void resize(size_type count, const T&) { if (count) failure(); }
    template<class... Args> constexpr iterator emplace(const_iterator, Args&&...) { failure(); }
    constexpr iterator insert(const_iterator, const T&) { failure(); }
    constexpr iterator insert(const_iterator, T&&) { failure(); }
    constexpr iterator insert(const_iterator position, size_type count, const T&) {
        require_empty(position); if (count) failure(); return nullptr;
    }
    template<input_iterator It, sentinel_for<It> End>
    constexpr iterator insert(const_iterator position, It first, End last) {
        require_empty(position); if (first != last) failure(); return nullptr;
    }
    constexpr iterator insert(const_iterator position, initializer_list<T> values) {
        require_empty(position); if (values.size()) failure(); return nullptr;
    }
    template<ranges::input_range R> constexpr iterator insert_range(const_iterator position, R&& range) {
        return insert(position, ranges::begin(range), ranges::end(range));
    }
    template<ranges::input_range R> constexpr void append_range(R&& range) {
        if (ranges::begin(range) != ranges::end(range)) failure();
    }
    constexpr iterator erase(const_iterator) { failure(); }
    constexpr iterator erase(const_iterator first, const_iterator last) {
        require_empty(first); require_empty(last); return nullptr;
    }
    template<input_iterator It, sentinel_for<It> End>
    constexpr void assign(It first, End last) { if (first != last) failure(); }
    template<ranges::input_range R> constexpr void assign_range(R&& range) {
        assign(ranges::begin(range), ranges::end(range));
    }
    constexpr void assign(size_type count, const T&) { if (count) failure(); }
    constexpr void assign(initializer_list<T> values) { if (values.size()) failure(); }
    constexpr void swap(inplace_vector&) noexcept {}
    friend constexpr bool operator==(const inplace_vector&, const inplace_vector&) noexcept { return true; }
    friend constexpr strong_ordering operator<=>(const inplace_vector&, const inplace_vector&) noexcept {
        return strong_ordering::equal;
    }
    friend constexpr void swap(inplace_vector&, inplace_vector&) noexcept {}
};
}

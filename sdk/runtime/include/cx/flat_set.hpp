// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/flat_set.hpp is freestanding. Use <flat_set> in hosted programs."
#endif
#ifndef _GLIBCXX_FLAT_SET
#define _GLIBCXX_FLAT_SET 1
#include "flat_common.hpp"

namespace std {
template<class Key, class Compare = less<Key>, class KeyContainer = vector<Key>>
class flat_set {
    static_assert(is_same_v<KeyContainer, vector<Key>>,
        "self flat_set currently supports its std::vector<Key> storage");
    static_assert(cx::detail::flat::relocatable<Key>,
        "self flat_set requires nothrow move construction/assignment/destruction");
    [[no_unique_address]] Compare compare_;
    KeyContainer keys_;

    template<class K> size_t lower_index(const K& key) const {
        size_t first = 0, count = keys_.size();
        while (count) {
            auto step = count / 2, middle = first + step;
            if (compare_(keys_[middle], key)) { first = middle + 1; count -= step + 1; }
            else count = step;
        }
        return first;
    }
    template<class K> size_t upper_index(const K& key) const {
        size_t first = 0, count = keys_.size();
        while (count) {
            auto step = count / 2, middle = first + step;
            if (!compare_(key, keys_[middle])) { first = middle + 1; count -= step + 1; }
            else count = step;
        }
        return first;
    }
    template<class K> bool equivalent_at(size_t index, const K& key) const {
        return index < keys_.size() && !compare_(key, keys_[index]);
    }
    void require_order() const {
        for (size_t i = 1; i < keys_.size(); ++i)
            if (!compare_(keys_[i - 1], keys_[i])) cx::detail::flat::failure();
    }
    void normalize() {
        cx::detail::flat::mutation guard{this};
        std::sort(keys_.begin(), keys_.end(), compare_);
        auto last = std::unique(keys_.begin(), keys_.end(), [this](const Key& a, const Key& b) {
            return !compare_(a, b) && !compare_(b, a);
        });
        keys_.erase(last, keys_.end());
        guard.commit();
    }
    struct move_parts { Compare compare; KeyContainer keys; };
    static move_parts take(flat_set& other) {
        cx::detail::flat::mutation guard{&other};
        move_parts result{other.compare_, std::move(other.keys_)};
        other.clear();
        guard.commit();
        return result;
    }
    explicit flat_set(move_parts&& parts)
        : compare_(std::move(parts.compare)), keys_(std::move(parts.keys)) {}

public:
    using key_type = Key;
    using value_type = Key;
    using key_compare = Compare;
    using value_compare = Compare;
    using container_type = KeyContainer;
    using size_type = typename container_type::size_type;
    using difference_type = typename container_type::difference_type;
    using reference = const value_type&;
    using const_reference = const value_type&;
    using iterator = typename container_type::const_iterator;
    using const_iterator = iterator;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = reverse_iterator;

    flat_set() = default;
    explicit flat_set(const Compare& comp) : compare_(comp) {}
    explicit flat_set(container_type values, const Compare& comp = Compare())
        : compare_(comp), keys_(std::move(values)) { normalize(); }
    flat_set(sorted_unique_t, container_type values, const Compare& comp = Compare())
        : compare_(comp), keys_(std::move(values)) { require_order(); }
    template<input_iterator It, sentinel_for<It> End>
    flat_set(It first, End last, const Compare& comp = Compare()) : compare_(comp) {
        insert(first, last);
    }
    template<input_iterator It, sentinel_for<It> End>
    flat_set(sorted_unique_t, It first, End last, const Compare& comp = Compare()) : compare_(comp) {
        insert(sorted_unique, first, last);
    }
    flat_set(initializer_list<Key> values, const Compare& comp = Compare())
        : flat_set(values.begin(), values.end(), comp) {}
    flat_set(sorted_unique_t, initializer_list<Key> values, const Compare& comp = Compare())
        : flat_set(sorted_unique, values.begin(), values.end(), comp) {}
    template<ranges::input_range R>
    flat_set(from_range_t, R&& range, const Compare& comp = Compare()) : compare_(comp) {
        insert_range(std::forward<R>(range));
    }
    flat_set(const flat_set& other) requires is_copy_constructible_v<Key> : compare_(other.compare_) {
        cx::detail::flat::mutation guard{this};
        for (const auto& key : other.keys_) {
            Key staged(key);
            keys_.emplace_back(std::move(staged));
        }
        guard.commit();
    }
    flat_set(const flat_set&) requires (!is_copy_constructible_v<Key>) = delete;
    flat_set(flat_set&& other) : flat_set(take(other)) {}
    flat_set& operator=(const flat_set& other) requires is_copy_constructible_v<Key> {
        if (this != &other) { flat_set temporary(other); swap(temporary); }
        return *this;
    }
    flat_set& operator=(const flat_set&) requires (!is_copy_constructible_v<Key>) = delete;
    flat_set& operator=(flat_set&& other) {
        if (this != &other) {
            cx::detail::flat::mutation guard{this, &other};
            compare_ = other.compare_;
            keys_ = std::move(other.keys_);
            other.clear();
            guard.commit();
        }
        return *this;
    }
    flat_set& operator=(initializer_list<Key> values) {
        flat_set temporary(values, compare_); swap(temporary); return *this;
    }

    iterator begin() noexcept { return keys_.cbegin(); }
    const_iterator begin() const noexcept { return keys_.cbegin(); }
    const_iterator cbegin() const noexcept { return keys_.cbegin(); }
    iterator end() noexcept { return keys_.cend(); }
    const_iterator end() const noexcept { return keys_.cend(); }
    const_iterator cend() const noexcept { return keys_.cend(); }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    const_reverse_iterator crbegin() const noexcept { return const_reverse_iterator(end()); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    const_reverse_iterator crend() const noexcept { return const_reverse_iterator(begin()); }
    [[nodiscard]] bool empty() const noexcept { return keys_.empty(); }
    size_type size() const noexcept { return keys_.size(); }
    size_type max_size() const noexcept { return keys_.max_size(); }
    void clear() noexcept { keys_.clear(); }
    key_compare key_comp() const { return compare_; }
    value_compare value_comp() const { return compare_; }
    const container_type& keys() const noexcept { return keys_; }

    template<class K> requires is_same_v<remove_cvref_t<K>, Key>
    pair<iterator, bool> insert(K&& key) {
        const auto index = lower_index(key);
        if (equivalent_at(index, key)) return {begin() + index, false};
        Key staged(std::forward<K>(key));
        cx::detail::flat::mutation guard{this};
        keys_.emplace(keys_.cbegin() + index, std::move(staged));
        guard.commit();
        return {begin() + index, true};
    }
    // Non-template overloads preserve the ordinary converting-key interface.
    pair<iterator, bool> insert(const Key& key) { return insert<const Key&>(key); }
    pair<iterator, bool> insert(Key&& key) { return insert<Key>(std::move(key)); }
    iterator insert(const_iterator, const Key& key) { return insert(key).first; }
    iterator insert(const_iterator, Key&& key) { return insert(std::move(key)).first; }
    template<class... Args> pair<iterator, bool> emplace(Args&&... args) {
        Key staged(std::forward<Args>(args)...); return insert(std::move(staged));
    }
    template<class... Args> iterator emplace_hint(const_iterator, Args&&... args) {
        return emplace(std::forward<Args>(args)...).first;
    }
    template<input_iterator It, sentinel_for<It> End>
    void insert(It first, End last) {
        cx::detail::flat::mutation guard{this};
        for (; first != last; ++first) { Key staged(*first); insert(std::move(staged)); }
        guard.commit();
    }
    template<input_iterator It, sentinel_for<It> End>
    void insert(sorted_unique_t, It first, End last) {
        cx::detail::flat::mutation guard{this};
        size_type previous = 0;
        bool have_previous = false;
        for (; first != last; ++first) {
            Key staged(*first);
            if (have_previous && !compare_(keys_[previous], staged)) cx::detail::flat::failure();
            auto result = insert(std::move(staged));
            previous = static_cast<size_type>(result.first - cbegin());
            have_previous = true;
        }
        guard.commit();
    }
    void insert(initializer_list<Key> values) { insert(values.begin(), values.end()); }
    void insert(sorted_unique_t tag, initializer_list<Key> values) { insert(tag, values.begin(), values.end()); }
    template<ranges::input_range R> void insert_range(R&& range) {
        insert(ranges::begin(range), ranges::end(range));
    }
    iterator erase(const_iterator position) { return keys_.erase(position); }
    iterator erase(const_iterator first, const_iterator last) { return keys_.erase(first, last); }
    size_type erase(const Key& key) {
        auto found = find(key); if (found == end()) return 0; erase(found); return 1;
    }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
        && (!is_convertible_v<K, const_iterator>)
    size_type erase(K&& key) {
        auto found = find(key); if (found == end()) return 0; erase(found); return 1;
    }

    iterator find(const Key& key) const {
        const auto index = lower_index(key);
        return equivalent_at(index, key) ? cbegin() + index : cend();
    }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    iterator find(const K& key) const {
        const auto index = lower_index(key);
        return equivalent_at(index, key) ? cbegin() + index : cend();
    }
    size_type count(const Key& key) const { return contains(key) ? 1 : 0; }
    bool contains(const Key& key) const { return find(key) != cend(); }
    iterator lower_bound(const Key& key) const { return cbegin() + lower_index(key); }
    iterator upper_bound(const Key& key) const { return cbegin() + upper_index(key); }
    pair<iterator, iterator> equal_range(const Key& key) const { return {lower_bound(key), upper_bound(key)}; }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    size_type count(const K& key) const { return contains(key) ? 1 : 0; }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    bool contains(const K& key) const { return find(key) != cend(); }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    iterator lower_bound(const K& key) const { return cbegin() + lower_index(key); }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    iterator upper_bound(const K& key) const { return cbegin() + upper_index(key); }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    pair<iterator, iterator> equal_range(const K& key) const { return {lower_bound(key), upper_bound(key)}; }

    container_type extract() && { return std::move(keys_); }
    void replace(container_type&& values) {
        cx::detail::flat::mutation guard{this};
        for (size_type i = 1; i < values.size(); ++i)
            if (!compare_(values[i - 1], values[i])) cx::detail::flat::failure();
        keys_ = std::move(values);
        guard.commit();
    }
    void swap(flat_set& other) {
        if (this == &other) return;
        cx::detail::flat::mutation guard{this, &other};
        using std::swap; swap(compare_, other.compare_); keys_.swap(other.keys_);
        guard.commit();
    }
    friend void swap(flat_set& a, flat_set& b) { a.swap(b); }
    friend bool operator==(const flat_set& a, const flat_set& b)
        requires requires { a.keys_ == b.keys_; } { return a.keys_ == b.keys_; }
};

template<class Key, class Compare, class Container, class Predicate>
typename flat_set<Key, Compare, Container>::size_type
erase_if(flat_set<Key, Compare, Container>& values, Predicate predicate) {
    const auto before = values.size();
    for (auto it = values.begin(); it != values.end();)
        if (predicate(*it)) it = values.erase(it); else ++it;
    return before - values.size();
}

template<class Key, class Compare = less<Key>>
flat_set(initializer_list<Key>, Compare = Compare()) -> flat_set<Key, Compare>;
template<class Key, class Compare = less<Key>>
flat_set(vector<Key>, Compare = Compare()) -> flat_set<Key, Compare>;
template<class Key, class Compare = less<Key>>
flat_set(sorted_unique_t, vector<Key>, Compare = Compare()) -> flat_set<Key, Compare>;
template<input_iterator It, sentinel_for<It> End, class Compare = less<iter_value_t<It>>>
flat_set(It, End, Compare = Compare()) -> flat_set<iter_value_t<It>, Compare>;
template<ranges::input_range R, class Compare = less<ranges::range_value_t<R>>>
flat_set(from_range_t, R&&, Compare = Compare()) -> flat_set<ranges::range_value_t<R>, Compare>;
}
#endif

// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/flat_map.hpp is freestanding. Use <flat_map> in hosted programs."
#endif
#ifndef _GLIBCXX_FLAT_MAP
#define _GLIBCXX_FLAT_MAP 1
#include "flat_common.hpp"

namespace std {
template<class Key, class T, class Compare = less<Key>,
    class KeyContainer = vector<Key>, class MappedContainer = vector<T>>
class flat_map {
    static_assert(is_same_v<KeyContainer, vector<Key>> && is_same_v<MappedContainer, vector<T>>,
        "self flat_map currently supports its std::vector<Key>/std::vector<T> storage");
    static_assert(cx::detail::flat::relocatable<Key> && cx::detail::flat::relocatable<T>,
        "self flat_map requires nothrow move construction/assignment/destruction");
    [[no_unique_address]] Compare compare_;
    KeyContainer keys_;
    MappedContainer values_;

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
        if (keys_.size() != values_.size()) cx::detail::flat::failure();
        for (size_t i = 1; i < keys_.size(); ++i)
            if (!compare_(keys_[i - 1], keys_[i])) cx::detail::flat::failure();
    }
    void normalize() {
        cx::detail::flat::mutation guard{this};
        if (keys_.size() != values_.size()) cx::detail::flat::failure();
        // Keep the two arrays paired throughout sorting. Stable ordering also
        // makes the first input value win when equivalent keys are removed.
        for (size_t i = 1; i < keys_.size(); ++i) {
            size_t position = i;
            while (position && compare_(keys_[position], keys_[position - 1])) {
                using std::swap;
                swap(keys_[position], keys_[position - 1]);
                swap(values_[position], values_[position - 1]);
                --position;
            }
        }
        size_t write = 0;
        for (size_t read = 0; read < keys_.size(); ++read) {
            if (write && !compare_(keys_[write - 1], keys_[read])) continue;
            if (write != read) {
                keys_[write] = std::move(keys_[read]);
                values_[write] = std::move(values_[read]);
            }
            ++write;
        }
        keys_.erase(keys_.cbegin() + write, keys_.cend());
        values_.erase(values_.cbegin() + write, values_.cend());
        guard.commit();
    }
    struct move_parts { Compare compare; KeyContainer keys; MappedContainer values; };
    static move_parts take(flat_map& other) {
        cx::detail::flat::mutation guard{&other};
        move_parts result{other.compare_, std::move(other.keys_), std::move(other.values_)};
        other.clear();
        guard.commit();
        return result;
    }
    explicit flat_map(move_parts&& parts)
        : compare_(std::move(parts.compare)), keys_(std::move(parts.keys)), values_(std::move(parts.values)) {}

    template<bool ReadOnly>
    class cursor {
        friend class flat_map;
        template<bool> friend class cursor;
        using key_cursor = typename KeyContainer::const_iterator;
        using mapped_cursor = conditional_t<ReadOnly,
            typename MappedContainer::const_iterator, typename MappedContainer::iterator>;
        key_cursor key_;
        mapped_cursor mapped_;
        cursor(key_cursor key, mapped_cursor mapped) : key_(std::move(key)), mapped_(std::move(mapped)) {}
    public:
        using iterator_category = random_access_iterator_tag;
        using iterator_concept = random_access_iterator_tag;
        using value_type = pair<Key, T>;
        using difference_type = typename KeyContainer::difference_type;
        using reference = pair<const Key&, conditional_t<ReadOnly, const T&, T&>>;
        struct arrow {
            reference value;
            const reference* operator->() const noexcept { return std::addressof(value); }
        };
        using pointer = arrow;

        cursor() = default;
        template<bool Other> requires (ReadOnly && !Other)
        cursor(const cursor<Other>& other) : key_(other.key_), mapped_(other.mapped_) {}
        reference operator*() const { return {*key_, *mapped_}; }
        pointer operator->() const { return {**this}; }
        reference operator[](difference_type n) const { return *(*this + n); }
        cursor& operator++() { ++key_; ++mapped_; return *this; }
        cursor operator++(int) { auto old = *this; ++*this; return old; }
        cursor& operator--() { --key_; --mapped_; return *this; }
        cursor operator--(int) { auto old = *this; --*this; return old; }
        cursor& operator+=(difference_type n) { key_ += n; mapped_ += n; return *this; }
        cursor& operator-=(difference_type n) { key_ -= n; mapped_ -= n; return *this; }
        cursor operator+(difference_type n) const { auto result = *this; result += n; return result; }
        cursor operator-(difference_type n) const { auto result = *this; result -= n; return result; }
        friend cursor operator+(difference_type n, const cursor& it) { return it + n; }
        template<bool Other> difference_type operator-(const cursor<Other>& other) const {
            return key_ - other.key_;
        }
        template<bool Other> bool operator==(const cursor<Other>& other) const { return key_ == other.key_; }
        template<bool Other> strong_ordering operator<=>(const cursor<Other>& other) const {
            return (key_ - other.key_) <=> difference_type(0);
        }
        friend auto iter_move(const cursor& it) noexcept {
            return pair<const Key&, conditional_t<ReadOnly, const T&&, T&&>>(
                *it.key_, std::move(*it.mapped_));
        }
    };

public:
    using key_type = Key;
    using mapped_type = T;
    using value_type = pair<Key, T>;
    using key_compare = Compare;
    using key_container_type = KeyContainer;
    using mapped_container_type = MappedContainer;
    using size_type = typename KeyContainer::size_type;
    using difference_type = typename KeyContainer::difference_type;
    using reference = pair<const Key&, T&>;
    using const_reference = pair<const Key&, const T&>;
    using iterator = cursor<false>;
    using const_iterator = cursor<true>;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    struct containers { key_container_type keys; mapped_container_type values; };
    class value_compare {
        friend class flat_map;
        Compare compare_;
        explicit value_compare(Compare comp) : compare_(std::move(comp)) {}
    public:
        bool operator()(const_reference a, const_reference b) const { return compare_(a.first, b.first); }
    };

private:
    iterator at_index(size_type index) { return {keys_.cbegin() + index, values_.begin() + index}; }
    const_iterator at_index(size_type index) const { return {keys_.cbegin() + index, values_.cbegin() + index}; }
    template<class K, class... Args>
    pair<iterator, bool> emplace_key(K&& key, Args&&... args) {
        const auto index = lower_index(key);
        if (equivalent_at(index, key)) return {at_index(index), false};
        // Both user constructors finish before either array changes. All
        // subsequent element moves use the supported no-throw profile.
        Key staged_key(std::forward<K>(key));
        T staged_value(std::forward<Args>(args)...);
        cx::detail::flat::mutation guard{this};
        keys_.emplace(keys_.cbegin() + index, std::move(staged_key));
        values_.emplace(values_.cbegin() + index, std::move(staged_value));
        guard.commit();
        return {at_index(index), true};
    }
    template<class K, class M>
    pair<iterator, bool> assign_key(K&& key, M&& value) {
        const auto index = lower_index(key);
        if (equivalent_at(index, key)) {
            T staged(std::forward<M>(value));
            values_[index] = std::move(staged);
            return {at_index(index), false};
        }
        return emplace_key(std::forward<K>(key), std::forward<M>(value));
    }

public:
    flat_map() = default;
    explicit flat_map(const Compare& comp) : compare_(comp) {}
    flat_map(key_container_type keys, mapped_container_type values, const Compare& comp = Compare())
        : compare_(comp), keys_(std::move(keys)), values_(std::move(values)) { normalize(); }
    flat_map(sorted_unique_t, key_container_type keys, mapped_container_type values,
        const Compare& comp = Compare())
        : compare_(comp), keys_(std::move(keys)), values_(std::move(values)) { require_order(); }
    template<input_iterator It, sentinel_for<It> End>
    flat_map(It first, End last, const Compare& comp = Compare()) : compare_(comp) { insert(first, last); }
    template<input_iterator It, sentinel_for<It> End>
    flat_map(sorted_unique_t, It first, End last, const Compare& comp = Compare()) : compare_(comp) {
        insert(sorted_unique, first, last);
    }
    flat_map(initializer_list<value_type> values, const Compare& comp = Compare())
        : flat_map(values.begin(), values.end(), comp) {}
    flat_map(sorted_unique_t, initializer_list<value_type> values, const Compare& comp = Compare())
        : flat_map(sorted_unique, values.begin(), values.end(), comp) {}
    template<ranges::input_range R>
    flat_map(from_range_t, R&& range, const Compare& comp = Compare()) : compare_(comp) {
        insert_range(std::forward<R>(range));
    }
    flat_map(const flat_map& other)
        requires (is_copy_constructible_v<Key> && is_copy_constructible_v<T>) : compare_(other.compare_) {
        cx::detail::flat::mutation guard{this};
        for (size_type i = 0; i < other.size(); ++i) {
            Key key(other.keys_[i]);
            T value(other.values_[i]);
            keys_.emplace_back(std::move(key));
            values_.emplace_back(std::move(value));
        }
        guard.commit();
    }
    flat_map(const flat_map&) requires (!is_copy_constructible_v<Key> || !is_copy_constructible_v<T>) = delete;
    flat_map(flat_map&& other) : flat_map(take(other)) {}
    flat_map& operator=(const flat_map& other)
        requires (is_copy_constructible_v<Key> && is_copy_constructible_v<T>) {
        if (this != &other) { flat_map temporary(other); swap(temporary); }
        return *this;
    }
    flat_map& operator=(const flat_map&) requires (!is_copy_constructible_v<Key> || !is_copy_constructible_v<T>) = delete;
    flat_map& operator=(flat_map&& other) {
        if (this != &other) {
            cx::detail::flat::mutation guard{this, &other};
            compare_ = other.compare_;
            keys_ = std::move(other.keys_);
            values_ = std::move(other.values_);
            other.clear();
            guard.commit();
        }
        return *this;
    }
    flat_map& operator=(initializer_list<value_type> values) {
        flat_map temporary(values, compare_); swap(temporary); return *this;
    }

    iterator begin() noexcept { return at_index(0); }
    const_iterator begin() const noexcept { return at_index(0); }
    const_iterator cbegin() const noexcept { return at_index(0); }
    iterator end() noexcept { return at_index(size()); }
    const_iterator end() const noexcept { return at_index(size()); }
    const_iterator cend() const noexcept { return at_index(size()); }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    const_reverse_iterator crbegin() const noexcept { return const_reverse_iterator(end()); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    const_reverse_iterator crend() const noexcept { return const_reverse_iterator(begin()); }
    [[nodiscard]] bool empty() const noexcept { return keys_.empty(); }
    size_type size() const noexcept { return keys_.size(); }
    size_type max_size() const noexcept { return std::min(keys_.max_size(), values_.max_size()); }
    void clear() noexcept { keys_.clear(); values_.clear(); }
    const key_container_type& keys() const noexcept { return keys_; }
    const mapped_container_type& values() const noexcept { return values_; }
    key_compare key_comp() const { return compare_; }
    value_compare value_comp() const { return value_compare(compare_); }

    T& operator[](const Key& key) requires is_default_constructible_v<T> { return try_emplace(key).first->second; }
    T& operator[](Key&& key) requires is_default_constructible_v<T> { return try_emplace(std::move(key)).first->second; }
    T& at(const Key& key) {
        auto it = find(key); if (it == end()) cx::detail::flat::failure(); return it->second;
    }
    const T& at(const Key& key) const {
        auto it = find(key); if (it == end()) cx::detail::flat::failure(); return it->second;
    }
    template<class... Args> pair<iterator, bool> try_emplace(const Key& key, Args&&... args) {
        return emplace_key(key, std::forward<Args>(args)...);
    }
    template<class... Args> pair<iterator, bool> try_emplace(Key&& key, Args&&... args) {
        return emplace_key(std::move(key), std::forward<Args>(args)...);
    }
    template<class... Args> iterator try_emplace(const_iterator, const Key& key, Args&&... args) {
        return try_emplace(key, std::forward<Args>(args)...).first;
    }
    template<class... Args> iterator try_emplace(const_iterator, Key&& key, Args&&... args) {
        return try_emplace(std::move(key), std::forward<Args>(args)...).first;
    }
    template<class M> requires is_constructible_v<T, M&&>
    pair<iterator, bool> insert_or_assign(const Key& key, M&& value) {
        return assign_key(key, std::forward<M>(value));
    }
    template<class M> requires is_constructible_v<T, M&&>
    pair<iterator, bool> insert_or_assign(Key&& key, M&& value) {
        return assign_key(std::move(key), std::forward<M>(value));
    }
    template<class M> requires is_constructible_v<T, M&&>
    iterator insert_or_assign(const_iterator, const Key& key, M&& value) {
        return insert_or_assign(key, std::forward<M>(value)).first;
    }
    template<class M> requires is_constructible_v<T, M&&>
    iterator insert_or_assign(const_iterator, Key&& key, M&& value) {
        return insert_or_assign(std::move(key), std::forward<M>(value)).first;
    }
    pair<iterator, bool> insert(const value_type& value) { return try_emplace(value.first, value.second); }
    pair<iterator, bool> insert(value_type&& value) { return try_emplace(std::move(value.first), std::move(value.second)); }
    template<class P> requires is_constructible_v<value_type, P&&>
    pair<iterator, bool> insert(P&& value) { value_type staged(std::forward<P>(value)); return insert(std::move(staged)); }
    iterator insert(const_iterator, const value_type& value) { return insert(value).first; }
    iterator insert(const_iterator, value_type&& value) { return insert(std::move(value)).first; }
    template<class P> requires is_constructible_v<value_type, P&&>
    iterator insert(const_iterator, P&& value) { return insert(std::forward<P>(value)).first; }
    template<class... Args> pair<iterator, bool> emplace(Args&&... args) {
        value_type staged(std::forward<Args>(args)...); return insert(std::move(staged));
    }
    template<class... Args> iterator emplace_hint(const_iterator, Args&&... args) {
        return emplace(std::forward<Args>(args)...).first;
    }
    template<input_iterator It, sentinel_for<It> End>
    void insert(It first, End last) {
        cx::detail::flat::mutation guard{this};
        for (; first != last; ++first) { value_type value(*first); insert(std::move(value)); }
        guard.commit();
    }
    template<input_iterator It, sentinel_for<It> End>
    void insert(sorted_unique_t, It first, End last) {
        cx::detail::flat::mutation guard{this};
        size_type previous = 0;
        bool have_previous = false;
        for (; first != last; ++first) {
            value_type value(*first);
            if (have_previous && !compare_(keys_[previous], value.first)) cx::detail::flat::failure();
            auto result = insert(std::move(value));
            previous = static_cast<size_type>(result.first - begin());
            have_previous = true;
        }
        guard.commit();
    }
    void insert(initializer_list<value_type> values) { insert(values.begin(), values.end()); }
    void insert(sorted_unique_t tag, initializer_list<value_type> values) { insert(tag, values.begin(), values.end()); }
    template<ranges::input_range R> void insert_range(R&& range) {
        insert(ranges::begin(range), ranges::end(range));
    }
    iterator erase(const_iterator position) {
        const auto index = position - cbegin();
        cx::detail::flat::mutation guard{this};
        keys_.erase(keys_.cbegin() + index);
        values_.erase(values_.cbegin() + index);
        guard.commit();
        return at_index(static_cast<size_type>(index));
    }
    iterator erase(iterator position) { return erase(const_iterator(position)); }
    iterator erase(const_iterator first, const_iterator last) {
        const auto from = first - cbegin(), to = last - cbegin();
        cx::detail::flat::mutation guard{this};
        keys_.erase(keys_.cbegin() + from, keys_.cbegin() + to);
        values_.erase(values_.cbegin() + from, values_.cbegin() + to);
        guard.commit();
        return at_index(static_cast<size_type>(from));
    }
    size_type erase(const Key& key) {
        auto found = find(key); if (found == end()) return 0; erase(found); return 1;
    }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
        && (!is_convertible_v<K, iterator>) && (!is_convertible_v<K, const_iterator>)
    size_type erase(K&& key) {
        auto found = find(key); if (found == end()) return 0; erase(found); return 1;
    }

    iterator find(const Key& key) {
        const auto index = lower_index(key); return equivalent_at(index, key) ? at_index(index) : end();
    }
    const_iterator find(const Key& key) const {
        const auto index = lower_index(key); return equivalent_at(index, key) ? at_index(index) : end();
    }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    iterator find(const K& key) {
        const auto index = lower_index(key); return equivalent_at(index, key) ? at_index(index) : end();
    }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    const_iterator find(const K& key) const {
        const auto index = lower_index(key); return equivalent_at(index, key) ? at_index(index) : end();
    }
    size_type count(const Key& key) const { return contains(key) ? 1 : 0; }
    bool contains(const Key& key) const { return find(key) != end(); }
    iterator lower_bound(const Key& key) { return at_index(lower_index(key)); }
    const_iterator lower_bound(const Key& key) const { return at_index(lower_index(key)); }
    iterator upper_bound(const Key& key) { return at_index(upper_index(key)); }
    const_iterator upper_bound(const Key& key) const { return at_index(upper_index(key)); }
    pair<iterator, iterator> equal_range(const Key& key) { return {lower_bound(key), upper_bound(key)}; }
    pair<const_iterator, const_iterator> equal_range(const Key& key) const { return {lower_bound(key), upper_bound(key)}; }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    size_type count(const K& key) const { return contains(key) ? 1 : 0; }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    bool contains(const K& key) const { return find(key) != end(); }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    iterator lower_bound(const K& key) { return at_index(lower_index(key)); }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    const_iterator lower_bound(const K& key) const { return at_index(lower_index(key)); }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    iterator upper_bound(const K& key) { return at_index(upper_index(key)); }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    const_iterator upper_bound(const K& key) const { return at_index(upper_index(key)); }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    pair<iterator, iterator> equal_range(const K& key) { return {lower_bound(key), upper_bound(key)}; }
    template<class K> requires cx::detail::flat::transparent<Compare, Key, K>
    pair<const_iterator, const_iterator> equal_range(const K& key) const { return {lower_bound(key), upper_bound(key)}; }

    containers extract() && { return {std::move(keys_), std::move(values_)}; }
    void replace(key_container_type&& keys, mapped_container_type&& values) {
        cx::detail::flat::mutation guard{this};
        if (keys.size() != values.size()) cx::detail::flat::failure();
        for (size_type i = 1; i < keys.size(); ++i)
            if (!compare_(keys[i - 1], keys[i])) cx::detail::flat::failure();
        keys_ = std::move(keys); values_ = std::move(values);
        guard.commit();
    }
    void swap(flat_map& other) {
        if (this == &other) return;
        cx::detail::flat::mutation guard{this, &other};
        using std::swap; swap(compare_, other.compare_);
        keys_.swap(other.keys_); values_.swap(other.values_);
        guard.commit();
    }
    friend void swap(flat_map& a, flat_map& b) { a.swap(b); }
    friend bool operator==(const flat_map& a, const flat_map& b)
        requires requires { a.keys_ == b.keys_; a.values_ == b.values_; } {
        return a.keys_ == b.keys_ && a.values_ == b.values_;
    }
};

template<class Key, class T, class Compare, class KC, class MC, class Predicate>
typename flat_map<Key, T, Compare, KC, MC>::size_type
erase_if(flat_map<Key, T, Compare, KC, MC>& values, Predicate predicate) {
    const auto before = values.size();
    for (auto it = values.begin(); it != values.end();)
        if (predicate(*it)) it = values.erase(it); else ++it;
    return before - values.size();
}
template<class Key, class T, class Compare = less<Key>>
flat_map(vector<Key>, vector<T>, Compare = Compare()) -> flat_map<Key, T, Compare>;
template<class Key, class T, class Compare = less<Key>>
flat_map(sorted_unique_t, vector<Key>, vector<T>, Compare = Compare()) -> flat_map<Key, T, Compare>;
template<class Key, class T, class Compare = less<Key>>
flat_map(initializer_list<pair<Key, T>>, Compare = Compare()) -> flat_map<Key, T, Compare>;
template<input_iterator It, sentinel_for<It> End,
    class Key = remove_const_t<typename iter_value_t<It>::first_type>,
    class T = typename iter_value_t<It>::second_type, class Compare = less<Key>>
flat_map(It, End, Compare = Compare()) -> flat_map<Key, T, Compare>;
template<ranges::input_range R,
    class Key = remove_const_t<typename ranges::range_value_t<R>::first_type>,
    class T = typename ranges::range_value_t<R>::second_type, class Compare = less<Key>>
flat_map(from_range_t, R&&, Compare = Compare()) -> flat_map<Key, T, Compare>;
}
#endif

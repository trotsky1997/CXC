// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <utility>
namespace linked_unit {
struct owned {
    inline static int live = 0;
    inline static int copies_before_throw = -1;
    inline static int constructions_before_throw = -1;
    int key, id;
    explicit owned(int k = 0, int identity = 0) : key(k), id(identity) {
#if defined(__cpp_exceptions)
        if (constructions_before_throw == 0) throw 31;
        if (constructions_before_throw > 0) --constructions_before_throw;
#endif
        ++live;
    }
    owned(const owned& other) : key(other.key), id(other.id) {
#if defined(__cpp_exceptions)
        if (copies_before_throw == 0) throw 32;
        if (copies_before_throw > 0) --copies_before_throw;
#endif
        ++live;
    }
    owned(owned&& other) noexcept(false) : key(other.key), id(std::exchange(other.id, -1)) { ++live; }
    owned& operator=(const owned&) = delete;
    owned& operator=(owned&&) = delete;
    ~owned() noexcept { --live; }
    friend bool operator==(const owned& a, const owned& b) noexcept { return a.key == b.key; }
    friend bool operator<(const owned& a, const owned& b) noexcept { return a.key < b.key; }
};
struct immovable {
    inline static int live = 0;
    int key, id;
    explicit immovable(int k, int identity) noexcept : key(k), id(identity) { ++live; }
    immovable(const immovable&) = delete;
    immovable(immovable&&) = delete;
    immovable& operator=(const immovable&) = delete;
    immovable& operator=(immovable&&) = delete;
    ~immovable() noexcept { --live; }
};
struct key_less {
    template<class T> bool operator()(const T& a, const T& b) const noexcept { return a.key < b.key; }
};
struct throwing_less {
    int* remaining;
    bool operator()(const owned& a, const owned& b) const {
#if defined(__cpp_exceptions)
        if (*remaining == 0) throw 33;
        --*remaining;
#endif
        return a.key < b.key;
    }
};
struct alignas(64) aligned_value { int value; explicit aligned_value(int v) noexcept : value(v) {} };
}

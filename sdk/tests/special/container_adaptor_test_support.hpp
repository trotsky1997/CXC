// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <utility>
namespace adaptor_unit {
struct owned {
    inline static int live = 0;
    inline static int copies_before_throw = -1;
    inline static int constructions_before_throw = -1;
    int value;
    explicit owned(int v = 0) : value(v) {
#if defined(__cpp_exceptions)
        if (constructions_before_throw == 0) throw 21;
        if (constructions_before_throw > 0) --constructions_before_throw;
#endif
        ++live;
    }
    owned(const owned& other) : value(other.value) {
#if defined(__cpp_exceptions)
        if (copies_before_throw == 0) throw 22;
        if (copies_before_throw > 0) --copies_before_throw;
#endif
        ++live;
    }
    owned(owned&& other) noexcept : value(std::exchange(other.value, -1)) { ++live; }
    owned& operator=(owned&& other) noexcept { value = std::exchange(other.value, -1); return *this; }
    owned& operator=(const owned& other) { owned staged(other); return *this = std::move(staged); }
    ~owned() noexcept { --live; }
    friend bool operator<(const owned& a, const owned& b) noexcept { return a.value < b.value; }
    friend bool operator==(const owned& a, const owned& b) noexcept { return a.value == b.value; }
};
struct immovable {
    inline static int live = 0;
    int value;
    explicit immovable(int v) noexcept : value(v) { ++live; }
    immovable(const immovable&) = delete;
    immovable(immovable&&) = delete;
    immovable& operator=(const immovable&) = delete;
    immovable& operator=(immovable&&) = delete;
    ~immovable() noexcept { --live; }
};
struct direction {
    bool minimum;
    bool operator()(int a, int b) const noexcept { return minimum ? a > b : a < b; }
};
struct throwing_less {
    inline static int comparisons_before_throw = -1;
    inline static bool reject_copy = false;
    throwing_less() = default;
    throwing_less(const throwing_less&) {
#if defined(__cpp_exceptions)
        if (reject_copy) throw 24;
#endif
    }
    throwing_less(throwing_less&&) noexcept = default;
    throwing_less& operator=(const throwing_less&) = default;
    throwing_less& operator=(throwing_less&&) noexcept = default;
    bool operator()(const owned& a, const owned& b) const {
#if defined(__cpp_exceptions)
        if (comparisons_before_throw == 0) throw 23;
        if (comparisons_before_throw > 0) --comparisons_before_throw;
#endif
        return a.value < b.value;
    }
};
}

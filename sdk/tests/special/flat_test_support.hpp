// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <utility>
namespace flat_unit {
struct probe { int value; };
struct transparent_less {
    using is_transparent = void;
    bool operator()(int a, int b) const noexcept { return a < b; }
    bool operator()(int a, probe b) const noexcept { return a < b.value; }
    bool operator()(probe a, int b) const noexcept { return a.value < b; }
};
struct move_key {
    int value;
    explicit move_key(int v) noexcept : value(v) {}
    move_key(const move_key&) = delete;
    move_key& operator=(const move_key&) = delete;
    move_key(move_key&& other) noexcept : value(std::exchange(other.value, -1)) {}
    move_key& operator=(move_key&& other) noexcept {
        value = std::exchange(other.value, -1); return *this;
    }
    friend bool operator<(const move_key& a, const move_key& b) noexcept { return a.value < b.value; }
};
struct owned {
    inline static int live = 0;
    inline static int constructed = 0;
    inline static int copies_before_throw = -1;
    inline static int reject_value = -1;
    int value;
    explicit owned(int v = 0) : value(v) {
#if defined(__cpp_exceptions)
        if (v == reject_value) throw 7;
#endif
        ++live; ++constructed;
    }
    owned(const owned& other) : value(other.value) {
#if defined(__cpp_exceptions)
        if (copies_before_throw == 0) throw 8;
        if (copies_before_throw > 0) --copies_before_throw;
#endif
        ++live; ++constructed;
    }
    owned(owned&& other) noexcept : value(std::exchange(other.value, -1)) { ++live; ++constructed; }
    owned& operator=(owned&& other) noexcept { value = std::exchange(other.value, -1); return *this; }
    owned& operator=(const owned& other) { owned staged(other); return *this = std::move(staged); }
    ~owned() noexcept { --live; }
    friend bool operator<(const owned& a, const owned& b) noexcept { return a.value < b.value; }
    friend bool operator==(const owned& a, const owned& b) noexcept { return a.value == b.value; }
};
struct failing_less {
    inline static int comparisons_before_throw = -1;
    bool operator()(int a, int b) const {
#if defined(__cpp_exceptions)
        if (comparisons_before_throw == 0) throw 9;
        if (comparisons_before_throw > 0) --comparisons_before_throw;
#endif
        return a < b;
    }
};
}

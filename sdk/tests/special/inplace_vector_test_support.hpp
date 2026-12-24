// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <utility>
namespace inplace_unit {
struct tracked {
    inline static int live = 0;
    inline static int constructed = 0;
    inline static int constructions_before_throw = -1;
    inline static int copies_before_throw = -1;
    inline static int destroyed[128]{};
    inline static int destroyed_count = 0;
    int value;
    explicit tracked(int v = 0) : value(v) {
#if defined(__cpp_exceptions)
        if (constructions_before_throw == 0) throw 11;
        if (constructions_before_throw > 0) --constructions_before_throw;
#endif
        ++live; ++constructed;
    }
    tracked(const tracked& other) : value(other.value) {
#if defined(__cpp_exceptions)
        if (copies_before_throw == 0) throw 12;
        if (copies_before_throw > 0) --copies_before_throw;
#endif
        ++live; ++constructed;
    }
    tracked(tracked&& other) noexcept : value(std::exchange(other.value, -1)) { ++live; ++constructed; }
    tracked& operator=(tracked&& other) noexcept { value = std::exchange(other.value, -1); return *this; }
    tracked& operator=(const tracked& other) { tracked staged(other); return *this = std::move(staged); }
    ~tracked() noexcept {
        if (destroyed_count < 128) destroyed[destroyed_count++] = value;
        --live;
    }
    friend bool operator==(const tracked& a, const tracked& b) noexcept { return a.value == b.value; }
};
struct no_default {
    no_default() = delete;
    explicit no_default(int) {}
    no_default(const no_default&) = delete;
    no_default(no_default&&) = delete;
    no_default& operator=(const no_default&) = delete;
    no_default& operator=(no_default&&) = delete;
};
struct alignas(64) aligned_value { int value; explicit aligned_value(int n) noexcept : value(n) {} };
}

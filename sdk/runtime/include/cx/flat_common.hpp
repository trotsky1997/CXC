// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx flat containers are the freestanding implementation. Use the standard headers in hosted programs."
#endif

#include <algorithm>
#include <compare>
#include <exception>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <type_traits>
#include <utility>
#include <vector>
#include "ranges.hpp"

namespace std {
struct sorted_unique_t { explicit sorted_unique_t() = default; };
inline constexpr sorted_unique_t sorted_unique{};
}

namespace cx::detail::flat {
[[noreturn]] inline void failure() noexcept { std::terminate(); }

// The current self vector guarantees relocation for this element profile.
// User construction/copy is staged outside its uncommitted storage.
template<class T>
inline constexpr bool relocatable = std::is_nothrow_move_constructible_v<T>
    && std::is_nothrow_move_assignable_v<T> && std::is_nothrow_destructible_v<T>;

template<class Compare, class Key, class Probe>
inline constexpr bool transparent = [] {
    if constexpr (requires { typename Compare::is_transparent; })
        return std::is_invocable_r_v<bool, const Compare&, const Key&, const Probe&>
            && std::is_invocable_r_v<bool, const Compare&, const Probe&, const Key&>;
    else return false;
}();

// A comparator may throw after reordering has begun. Emptying the affected
// containers restores the sorted/paired invariants and releases every element.
template<class Owner>
struct mutation {
    Owner* first;
    Owner* second = nullptr;
    bool complete = false;
    ~mutation() noexcept {
        if (!complete) {
            first->clear();
            if (second && second != first) second->clear();
        }
    }
    void commit() noexcept { complete = true; }
};
}

// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx container adaptors are freestanding. Use the standard headers in hosted programs."
#endif
#include <algorithm>
#include <compare>
#include <deque>
#include <list>
#include <exception>
#include <functional>
#include <iterator>
#include <type_traits>
#include <utility>
#include <vector>
#include "ranges.hpp"

namespace cx::detail::adaptor {
template<class C> inline constexpr bool node_sequence = false;
template<class T, class Alloc> inline constexpr bool node_sequence<std::deque<T, Alloc>> = true;
template<class T, class Alloc> inline constexpr bool node_sequence<std::list<T, Alloc>> = true;
template<class T> inline constexpr bool relocatable = std::is_nothrow_move_constructible_v<T>
    && std::is_nothrow_move_assignable_v<T> && std::is_nothrow_destructible_v<T>;
[[noreturn]] inline void failure() noexcept { std::terminate(); }

template<class Container, class... Args>
decltype(auto) append(Container& values, Args&&... args) {
    using T = typename Container::value_type;
    if constexpr (node_sequence<Container>) {
        // The self deque allocates/constructs one node under its own guard.
        // It supports direct construction of immovable elements as well.
        return values.emplace_back(std::forward<Args>(args)...);
    } else {
        static_assert(relocatable<T>, "self sequence adaptor storage requires nothrow element relocation");
        // User construction finishes before vector relocation can begin.
        T staged(std::forward<Args>(args)...);
        return values.emplace_back(std::move(staged));
    }
}
template<class Container, class It, class End>
void append_sequence(Container& values, It first, End last) {
    for (; first != last; ++first) append(values, *first);
}
template<class Container>
void copy_sequence(Container& destination, const Container& source) {
    append_sequence(destination, source.begin(), source.end());
}
template<class Container> struct heap_mutation {
    Container* first;
    Container* second = nullptr;
    bool complete = false;
    ~heap_mutation() noexcept {
        if (!complete) {
            first->clear();
            if (second && second != first) second->clear();
        }
    }
    void commit() noexcept { complete = true; }
};
}

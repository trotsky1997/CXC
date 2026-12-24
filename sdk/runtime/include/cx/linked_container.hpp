// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx linked containers are freestanding. Use the standard headers in hosted programs."
#endif
#include "memory.hpp"
#include "ranges.hpp"
#include <algorithm>
#include <compare>
#include <exception>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <type_traits>
#include <utility>

namespace cx::detail::linked {
[[noreturn]] inline void failure() noexcept { std::terminate(); }
template<class Node, class... Args> Node* create(Args&&... args) {
    auto* memory = std::allocator<Node>{}.allocate(1);
    struct allocation_guard {
        Node* memory;
        ~allocation_guard() noexcept { if (memory) std::allocator<Node>{}.deallocate(memory, 1); }
    } guard{memory};
    std::construct_at(memory, std::forward<Args>(args)...);
    guard.memory = nullptr;
    return memory;
}
template<class Node> void destroy(Node* object) noexcept {
    std::destroy_at(object);
    std::allocator<Node>{}.deallocate(object, 1);
}
template<class Node> constexpr std::size_t max_nodes() noexcept {
    constexpr auto bytes = std::size_t(std::numeric_limits<std::ptrdiff_t>::max());
    return bytes / sizeof(Node);
}
template<class T> auto compare(const T& a, const T& b) {
    if constexpr (requires { a <=> b; }) return a <=> b;
    else return a < b ? std::weak_ordering::less
        : b < a ? std::weak_ordering::greater : std::weak_ordering::equivalent;
}
}

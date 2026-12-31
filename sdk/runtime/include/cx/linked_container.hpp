// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx linked containers are freestanding. Use the standard headers in hosted programs."
#endif
#if defined(CX_NATIVE_SELECTED_LIST) || defined(CX_NATIVE_SELECTED_FORWARD_LIST) || defined(CX_NATIVE_SELECTED_MAP) || defined(CX_NATIVE_SELECTED_UNORDERED)
#include <memory>
#include <iterator>
#include <utility>
#include <type_traits>
#else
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
#endif

namespace cx::detail::linked {
[[noreturn]] inline void failure() noexcept {
#if defined(CX_NATIVE_SELECTED_LIST) || defined(CX_NATIVE_SELECTED_FORWARD_LIST) || defined(CX_NATIVE_SELECTED_MAP) || defined(CX_NATIVE_SELECTED_UNORDERED)
    __builtin_trap(); // Explicit selected invalid-iterator precondition.
#else
    std::terminate();
#endif
}
template<class Node, class... Args> Node* create(Args&&... args) {
    auto* memory = std::allocator<Node>{}.allocate(1);
    struct allocation_guard {
        Node* memory;
        ~allocation_guard() noexcept { if (memory) std::allocator<Node>{}.deallocate(memory, 1); }
    } guard{memory};
#if defined(CX_NATIVE_SELECTED_LIST) || defined(CX_NATIVE_SELECTED_FORWARD_LIST) || defined(CX_NATIVE_SELECTED_MAP) || defined(CX_NATIVE_SELECTED_UNORDERED)
    std::allocator<Node> allocator;
    std::allocator_traits<std::allocator<Node>>::construct(allocator,memory,std::forward<Args>(args)...);
#else
    std::construct_at(memory, std::forward<Args>(args)...);
#endif
    guard.memory = nullptr;
    return memory;
}
template<class Node> void destroy(Node* object) noexcept {
#if defined(CX_NATIVE_SELECTED_LIST) || defined(CX_NATIVE_SELECTED_FORWARD_LIST) || defined(CX_NATIVE_SELECTED_MAP) || defined(CX_NATIVE_SELECTED_UNORDERED)
    std::allocator<Node> allocator;
    std::allocator_traits<std::allocator<Node>>::destroy(allocator,object);
#else
    std::destroy_at(object);
#endif
    std::allocator<Node>{}.deallocate(object, 1);
}
template<class Node> constexpr std::size_t max_nodes() noexcept {
#if defined(CX_NATIVE_SELECTED_LIST) || defined(CX_NATIVE_SELECTED_FORWARD_LIST) || defined(CX_NATIVE_SELECTED_MAP) || defined(CX_NATIVE_SELECTED_UNORDERED)
    constexpr auto bytes = std::size_t(__PTRDIFF_MAX__);
#else
    constexpr auto bytes = std::size_t(std::numeric_limits<std::ptrdiff_t>::max());
#endif
    return bytes / sizeof(Node);
}
#if !defined(CX_NATIVE_SELECTED_LIST) && !defined(CX_NATIVE_SELECTED_FORWARD_LIST) && !defined(CX_NATIVE_SELECTED_MAP) && !defined(CX_NATIVE_SELECTED_UNORDERED)
template<class T> auto compare(const T& a, const T& b) {
    if constexpr (requires { a <=> b; }) return a <=> b;
    else return a < b ? std::weak_ordering::less
        : b < a ? std::weak_ordering::greater : std::weak_ordering::equivalent;
}
#endif
}

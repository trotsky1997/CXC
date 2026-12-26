// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/type_traits_core.hpp>

namespace cx::rt {

// Casts only: neither operation itself performs a move construction.
template<class T>
constexpr remove_reference_t<T>&& move(T&& value) noexcept {
    return static_cast<remove_reference_t<T>&&>(value);
}

template<class T>
constexpr T&& forward(remove_reference_t<T>& value) noexcept {
    return static_cast<T&&>(value);
}

template<class T>
constexpr T&& forward(remove_reference_t<T>&& value) noexcept {
    static_assert(!is_lvalue_reference<T>::value,
                  "cx::rt::forward cannot forward an rvalue as an lvalue reference");
    return static_cast<T&&>(value);
}

// Only for an unevaluated expression with a referenceable T. No definition
// is supplied. Other standard declval cases are outside this small kernel.
template<class T> T&& declval() noexcept;

// Public aggregate with two actual elements, normal aggregate semantics.
// No converting/allocator constructor, tuple protocol or deduction guide.
template<class First, class Second> struct pair {
    using first_type = First;
    using second_type = Second;
    First first;
    Second second;
};

} // namespace cx::rt

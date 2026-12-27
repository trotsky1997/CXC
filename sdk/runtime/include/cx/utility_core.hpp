// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/type_traits_core.hpp>
#include <cx/declval_core.hpp>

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

namespace pair_detail {
// The default form is implicit only if both elements accept an empty
// initializer list in a copy-initialization context. Never define or
// evaluate the observation function.
template<class T> void accept_default(const T&);
template<class T> inline constexpr bool implicit_default =
    requires { accept_default<T>({}); };
}

// Selected nonaggregate two-element value. Keep one canonical identity
// across utility, map and tuple; no arbitrary single-element construction.
// Same-type special members use the language's actual implicit operations.
template<class First, class Second> struct pair {
    using first_type = First;
    using second_type = Second;
    First first;
    Second second;

    constexpr explicit(!pair_detail::implicit_default<First> ||
                       !pair_detail::implicit_default<Second>) pair()
        requires (__is_constructible(First) && __is_constructible(Second))
        :first(),second() {}

    template<class A=First,class B=Second>
    constexpr explicit(!__is_convertible(A,First) || !__is_convertible(B,Second))
    pair(A&& a,B&& b)
        requires (__is_constructible(First,A) && __is_constructible(Second,B) &&
                  !__reference_constructs_from_temporary(First,A&&) &&
                  !__reference_constructs_from_temporary(Second,B&&))
        :first(cx::rt::forward<A>(a)),second(cx::rt::forward<B>(b)) {}
};

} // namespace cx::rt

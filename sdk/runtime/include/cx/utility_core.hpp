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

// Finite selected same-enum exchange. Actual type category and top-level
// qualifiers are checked; mutable lvalues are required. No class, union,
// array, pointer or generic ownership/relocation contract is inferred.
template<class T>
constexpr void swap(T& left,T& right) noexcept
    requires (__is_enum(T) && is_same<T,remove_cv_t<T>>::value) {
    T saved=left;
    left=right;
    right=saved;
}

// Finite selected 8-byte, 8-aligned union exchange. Use only actual
// trivial, nothrow language move operations; no manual object bytes or
// arbitrary active-member/ownership inference. Caller keeps tag/owner
// correlation and live union lifetimes. No general class swap.
template<class T>
constexpr void swap(T& left,T& right) noexcept
    requires (__is_union(T) && is_same<T,remove_cv_t<T>>::value &&
              sizeof(T)==8 && alignof(T)==8 &&
              __is_trivially_copyable(T) &&
              __is_trivially_constructible(T,T&&) &&
              __is_trivially_assignable(T&,T&&) &&
              __is_trivially_destructible(T) &&
              __is_nothrow_constructible(T,T&&) &&
              __is_nothrow_assignable(T&,T&&)) {
    T saved=cx::rt::move(left);
    left=cx::rt::move(right);
    right=cx::rt::move(saved);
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

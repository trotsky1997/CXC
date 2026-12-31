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
// Internal node construction for a missing map key. This tag keeps
// pair(key) ill-formed and avoids a temporary mapped object.
struct default_mapped_t {};
struct mapped_args_t {};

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

    template<class A>
    constexpr explicit pair(pair_detail::default_mapped_t, A&& a)
        requires (__is_constructible(First,A) && __is_constructible(Second) &&
                  !__reference_constructs_from_temporary(First,A&&))
        :first(cx::rt::forward<A>(a)),second() {}

    // A missing map node constructs both members in their final
    // storage. Multiple mapped arguments never materialize a temporary.
    template<class A,class... Args>
    constexpr explicit pair(pair_detail::mapped_args_t, A&& a,Args&&... args)
        requires (sizeof...(Args)>1 && __is_constructible(First,A&&) &&
                  __is_constructible(Second,Args&&...) &&
                  !__reference_constructs_from_temporary(First,A&&))
        :first(cx::rt::forward<A>(a)),second(cx::rt::forward<Args>(args)...) {}

    template<class A=First,class B=Second>
    constexpr explicit(!__is_convertible(A,First) || !__is_convertible(B,Second))
    pair(A&& a,B&& b)
        requires (__is_constructible(First,A) && __is_constructible(Second,B) &&
                  !__reference_constructs_from_temporary(First,A&&) &&
                  !__reference_constructs_from_temporary(Second,B&&))
        :first(cx::rt::forward<A>(a)),second(cx::rt::forward<B>(b)) {}

    // Cross-type value pairs, including null and cv pointer conversions.
    // Leave same-type special members implicit. No reference into a
    // source pair is retained when the source lifetime ends.
    template<class A,class B>
    constexpr explicit(!__is_convertible(const A&,First) || !__is_convertible(const B&,Second))
    pair(const pair<A,B>& source)
        requires ((!is_same<A,First>::value || !is_same<B,Second>::value) &&
                  !is_reference<First>::value && !is_reference<Second>::value &&
                  __is_constructible(First,const A&) && __is_constructible(Second,const B&))
        :first(source.first),second(source.second) {}

    template<class A,class B>
    constexpr explicit(!__is_convertible(A&&,First) || !__is_convertible(B&&,Second))
    pair(pair<A,B>&& source)
        requires ((!is_same<A,First>::value || !is_same<B,Second>::value) &&
                  !is_reference<First>::value && !is_reference<Second>::value &&
                  __is_constructible(First,A&&) && __is_constructible(Second,B&&))
        :first(cx::rt::forward<A>(source.first)),second(cx::rt::forward<B>(source.second)) {}

    // Same-type comparisons. Decide on the first component before
    // touching the second. Ordering needs only the element less-than.
    constexpr bool operator==(const pair& other) const {
        if (first == other.first) return static_cast<bool>(second == other.second);
        return false;
    }

    constexpr bool operator<(const pair& other) const {
        if (first < other.first) return true;
        if (other.first < first) return false;
        if constexpr (__is_floating_point(remove_cvref_t<First>))
            if (first != other.first) return false;
        return static_cast<bool>(second < other.second);
    }

    constexpr bool operator>(const pair& other) const {
        return other < *this;
    }
    constexpr bool operator<=(const pair& other) const {
        if (first < other.first) return true;
        if (other.first < first) return false;
        if constexpr (__is_floating_point(remove_cvref_t<First>))
            if (first != other.first) return false;
        if constexpr (__is_floating_point(remove_cvref_t<Second>))
            return second <= other.second;
        else return !(other.second < second);
    }
    constexpr bool operator>=(const pair& other) const {return other <= *this;}
};

// By-value deduction decays arrays and functions and strips top-level cv.
template<class A,class B> pair(A,B)->pair<A,B>;

} // namespace cx::rt

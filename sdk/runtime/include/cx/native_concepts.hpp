// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native concepts requires -ffreestanding"
#endif
#include <cx/type_traits_core.hpp>
#include <cx/declval_core.hpp>
#include <type_traits>

// Finite actual C++ concepts backed by the frontend's distinct typed
// integral/constructibility/nothrow destruction queries. No syntactic
// always-true concepts, ranges, generic semantic concept suite or
// guessed class ownership/Strict lifetime proof.
namespace std {
template<class T,class U>
concept same_as = cx::rt::is_same<T,U>::value && cx::rt::is_same<U,T>::value;
template<class Derived,class Base>
concept derived_from = is_base_of<Base,Derived>::value &&
    is_convertible<const volatile Derived*,const volatile Base*>::value;
template<class T>
concept integral = __is_integral(T);
template<class T>
concept floating_point = __is_floating_point(T);
template<class T>
concept signed_integral = integral<T> && __is_signed(T);
template<class T>
concept unsigned_integral = integral<T> && !signed_integral<T>;
template<class From,class To>
concept convertible_to = __is_convertible(From,To) &&
    ((same_as<cx::rt::remove_cv_t<From>,void> && same_as<cx::rt::remove_cv_t<To>,void>) ||
     requires { static_cast<To>(cx::rt::declval<From>()); });
template<class T>
concept destructible = __is_nothrow_destructible(T);
template<class T,class... Args>
concept constructible_from = destructible<T> && __is_constructible(T,Args...);
template<class T>
concept move_constructible = constructible_from<T,T> && convertible_to<T,T>;
template<class F,class... A>
concept invocable = is_invocable_v<F,A...>;
template<class F,class... A>
concept regular_invocable = invocable<F,A...>;
template<class F,class... A>
concept predicate = regular_invocable<F,A...> && convertible_to<invoke_result_t<F,A...>,bool>
    && requires { { !cx::rt::declval<invoke_result_t<F,A...>>() } -> convertible_to<bool>; };
}

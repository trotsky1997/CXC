// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native concepts requires -ffreestanding"
#endif
#include <cx/type_traits_core.hpp>

// Finite actual C++ concepts backed by the frontend's distinct typed
// integral/constructibility/nothrow destruction queries. No syntactic
// always-true concepts, ranges, generic semantic concept suite or
// guessed class ownership/Strict lifetime proof.
namespace std {
template<class T,class U>
concept same_as = cx::rt::is_same<T,U>::value && cx::rt::is_same<U,T>::value;
template<class T>
concept integral = __is_integral(T);
template<class T>
concept destructible = __is_nothrow_destructible(T);
template<class T,class... Args>
concept constructible_from = destructible<T> && __is_constructible(T,Args...);
}

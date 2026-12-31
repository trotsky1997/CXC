// SPDX-License-Identifier: Apache-2.0
#include <cx/pointer_predicate_patterns.hpp>
static_assert(!cx::rt::trait_detail::is_pointer_impl<int>::value);
static_assert(cx::rt::trait_detail::is_pointer_impl<int*>::value);
static_assert(cx::rt::trait_detail::is_pointer_impl<const int*>::value);
static_assert(!cx::rt::trait_detail::is_pointer_impl<int* const>::value);
static_assert(!cx::rt::trait_detail::is_pointer_impl<const volatile int* const>::value);
static_assert(!cx::rt::trait_detail::is_pointer_impl<int*&>::value);
static_assert(!cx::rt::is_pointer<int>::value);
static_assert(!cx::rt::is_pointer<const int>::value);
static_assert(cx::rt::is_pointer<int*>::value);
static_assert(cx::rt::is_pointer<const int*>::value);
static_assert(cx::rt::is_pointer<int* const>::value);
static_assert(cx::rt::is_pointer<const volatile int* const>::value);
static_assert(cx::rt::is_pointer<int* volatile>::value);
static_assert(!cx::rt::is_pointer<int*&>::value);
static_assert(!cx::rt::is_pointer<int*&&>::value);
static_assert(!cx::rt::is_pointer<void>::value);
static_assert(cx::rt::is_pointer<const int* volatile>::value);
int main(){return 42;}

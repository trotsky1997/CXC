// SPDX-License-Identifier: Apache-2.0
#include <cx/reference_or_patterns.hpp>
static_assert(!cx::rt::is_reference<int>::value);
static_assert(!cx::rt::is_reference<const volatile int>::value);
static_assert(cx::rt::is_reference<const int&>::value);
static_assert(cx::rt::is_reference<volatile int&&>::value);
static_assert(!cx::rt::is_reference<const int*>::value);
static_assert(!cx::rt::is_reference<int* const>::value);
static_assert(cx::rt::is_reference<int* const&>::value);
static_assert(cx::rt::is_reference<const int*&&>::value);
static_assert(!cx::rt::is_reference<unsigned long>::value);
static_assert(cx::rt::is_reference<const unsigned long&>::value);
static_assert(cx::rt::is_reference<int&>::value);
static_assert(cx::rt::is_reference<int&&>::value);
static_assert(!cx::rt::is_reference<void>::value);
int main(){return 42;}

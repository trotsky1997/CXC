// SPDX-License-Identifier: Apache-2.0
#include <cx/unary_type_predicates.hpp>
static_assert(!cx::rt::is_const<int>::value);
static_assert(cx::rt::is_const<const int>::value);
static_assert(!cx::rt::is_const<volatile int>::value);
static_assert(cx::rt::is_const<const volatile int>::value);
static_assert(!cx::rt::is_const<const int&>::value);
static_assert(!cx::rt::is_const<const int*>::value);
static_assert(cx::rt::is_const<int* const>::value);
static_assert(!cx::rt::is_lvalue_reference<int>::value);
static_assert(cx::rt::is_lvalue_reference<const int&>::value);
static_assert(!cx::rt::is_lvalue_reference<int&&>::value);
static_assert(cx::rt::is_lvalue_reference<int* const&>::value);
static_assert(!cx::rt::is_rvalue_reference<int>::value);
static_assert(cx::rt::is_rvalue_reference<const int&&>::value);
static_assert(!cx::rt::is_rvalue_reference<int&>::value);
static_assert(cx::rt::is_rvalue_reference<int* const&&>::value);
static_assert(!cx::rt::is_const<const volatile int&&>::value);
static_assert(!cx::rt::is_rvalue_reference<const int&>::value);
int main(){return 42;}

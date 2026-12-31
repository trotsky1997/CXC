// SPDX-License-Identifier: Apache-2.0
#include <cx/remove_pointer_patterns.hpp>
static_assert(__is_same(cx::rt::remove_pointer_t<int>,int));
static_assert(__is_same(cx::rt::remove_pointer_t<const int>,const int));
static_assert(__is_same(cx::rt::remove_pointer_t<volatile unsigned>,volatile unsigned));
static_assert(__is_same(cx::rt::remove_pointer_t<int*>,int));
static_assert(__is_same(cx::rt::remove_pointer_t<const int*>,const int));
static_assert(__is_same(cx::rt::remove_pointer_t<int* const>,int));
static_assert(__is_same(cx::rt::remove_pointer_t<const volatile int* const>,const volatile int));
static_assert(__is_same(cx::rt::remove_pointer_t<unsigned* volatile>,unsigned));
static_assert(__is_same(cx::rt::remove_pointer_t<bool* const volatile>,bool));
static_assert(__is_same(cx::rt::remove_pointer_t<const int&>,const int&));
static_assert(__is_same(cx::rt::remove_pointer_t<int*&>,int*&));
static_assert(__is_same(cx::rt::remove_pointer_t<const int*&&>,const int*&&));
int main(){return 42;}

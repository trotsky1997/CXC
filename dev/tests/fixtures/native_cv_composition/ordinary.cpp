// SPDX-License-Identifier: Apache-2.0
#include <cx/cv_composition_patterns.hpp>
static_assert(__is_same(cx::rt::remove_cv_t<int>,int));
static_assert(__is_same(cx::rt::remove_cv_t<const int>,int));
static_assert(__is_same(cx::rt::remove_cv_t<volatile unsigned>,unsigned));
static_assert(__is_same(cx::rt::remove_cv_t<const volatile bool>,bool));
static_assert(__is_same(cx::rt::remove_cv_t<const int&>,const int&));
static_assert(__is_same(cx::rt::remove_cv_t<volatile int&&>,volatile int&&));
static_assert(__is_same(cx::rt::remove_cv_t<const int*>,const int*));
static_assert(__is_same(cx::rt::remove_cv_t<const volatile int* const>,const volatile int*));
static_assert(__is_same(cx::rt::remove_cvref_t<const int&>,int));
static_assert(__is_same(cx::rt::remove_cvref_t<volatile unsigned&&>,unsigned));
static_assert(__is_same(cx::rt::remove_cvref_t<const volatile bool>,bool));
static_assert(__is_same(cx::rt::remove_cvref_t<const int* const&>,const int*));
int main(){return 42;}

// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx stream headers are freestanding. Use the standard headers when hosted."
#endif
#ifndef _GLIBCXX_IOSFWD
#define _GLIBCXX_IOSFWD 1
#include <bits/char_traits.h>
#include <bits/postypes.h>
#include <cstddef>
#include "iosfwd_declarations.hpp"
namespace std {
template<class C, class Traits>
basic_ostream<C, Traits>& __ostream_insert(basic_ostream<C, Traits>&, const C*, streamsize);
}
#endif

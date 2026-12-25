// SPDX-License-Identifier: Apache-2.0
#pragma once

// Explicit support profile for the native compiler's scalar Cpp2 subset.
// It is preincluded before the generated source includes the hosted support
// library. Scalar "in" parameters retain Cpp2's const by-value convention.
#ifndef CPP2_CPP2UTIL_H
#define CPP2_CPP2UTIL_H

// Match the hosted Cpp2 support macros for a compiler that supports requires.
// Never erase the constraint when using the experimental native scalar profile.
#define CPP2_REQUIRES(...) requires (__VA_ARGS__)
#define CPP2_REQUIRES_(...) requires (__VA_ARGS__)

namespace cpp2::impl {

template<class T> struct native_core_in;

#define CXC_CPP2_SCALAR_IN(T) \
    template<> struct native_core_in<T> { using type = const T; };

CXC_CPP2_SCALAR_IN(bool)
CXC_CPP2_SCALAR_IN(char)
CXC_CPP2_SCALAR_IN(signed char)
CXC_CPP2_SCALAR_IN(unsigned char)
CXC_CPP2_SCALAR_IN(wchar_t)
CXC_CPP2_SCALAR_IN(char8_t)
CXC_CPP2_SCALAR_IN(char16_t)
CXC_CPP2_SCALAR_IN(char32_t)
CXC_CPP2_SCALAR_IN(short)
CXC_CPP2_SCALAR_IN(unsigned short)
CXC_CPP2_SCALAR_IN(int)
CXC_CPP2_SCALAR_IN(unsigned int)
CXC_CPP2_SCALAR_IN(long)
CXC_CPP2_SCALAR_IN(unsigned long)
CXC_CPP2_SCALAR_IN(long long)
CXC_CPP2_SCALAR_IN(unsigned long long)
CXC_CPP2_SCALAR_IN(float)
CXC_CPP2_SCALAR_IN(double)

#undef CXC_CPP2_SCALAR_IN

template<class T> struct native_core_in<T*> { using type = T* const; };
template<class T> struct native_core_in<const T> : native_core_in<T> {};

template<class T>
using in = typename native_core_in<T>::type;

} // namespace cpp2::impl

#endif

// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace driver {

// These builtin templates depend on language semantics alone. Cross-target
// setup must be usable without the host directory and compiler probes.
inline const char* builtin_template_declarations()
{
	// Clang's builtin templates (GCC 14's too) as alias templates:
	// __make_integer_seq<S, T, N> is S<T, 0, ..., N-1> (by __integer_pack)
	// and __type_pack_element<I, T...> the I-th type of the pack.
	return "template<template<class _Tp, _Tp...> class _Sp, class _Tp, _Tp _Np> using __make_integer_seq = "
		   "_Sp<_Tp, __integer_pack(_Np)...>;\n"
		   "template<unsigned long _Ip, class... _Tp> struct __cppgm_type_pack_element;\n"
		   "template<class _Hp, class... _Tp> struct __cppgm_type_pack_element<0, _Hp, _Tp...> { typedef _Hp type; };\n"
		   "template<unsigned long _Ip, class _Hp, class... _Tp> struct __cppgm_type_pack_element<_Ip, _Hp, _Tp...> "
		   ": __cppgm_type_pack_element<_Ip - 1, _Tp...> {};\n"
		   "template<unsigned long _Ip, class... _Tp> using __type_pack_element = "
		   "typename __cppgm_type_pack_element<_Ip, _Tp...>::type;\n";
}

} // namespace driver

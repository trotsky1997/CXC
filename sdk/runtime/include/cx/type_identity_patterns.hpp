// SPDX-License-Identifier: Apache-2.0
#pragma once
// Original dependency-free type-only patterns; no runtime data or members.
namespace cx::rt {
template<class T> struct type_identity { using type = T; };

template<class T> struct remove_reference { using type = T; };
template<class T> struct remove_reference<T&> { using type = T; };
template<class T> struct remove_reference<T&&> { using type = T; };

template<class T> using type_identity_t = typename type_identity<T>::type;
template<class T> using remove_reference_t = typename remove_reference<T>::type;
template<class...> using void_t = void;

template<class T> struct remove_const { using type = T; };
template<class T> struct remove_const<const T> { using type = T; };
template<class T> struct remove_volatile { using type = T; };
template<class T> struct remove_volatile<volatile T> { using type = T; };

namespace trait_detail {
template<class T> struct remove_pointer_impl { using type = T; };
template<class T> struct remove_pointer_impl<T*> { using type = T; };
}
} // namespace cx::rt

// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/type_identity_patterns.hpp>
// Existing exact composed type transformations.
namespace cx::rt {
template<class T> struct remove_cv {
    using type = typename remove_const<typename remove_volatile<T>::type>::type;
};
template<class T> using remove_cv_t = typename remove_cv<T>::type;
template<class T> struct remove_cvref { using type = remove_cv_t<remove_reference_t<T>>; };
template<class T> using remove_cvref_t = typename remove_cvref<T>::type;

} // namespace cx::rt

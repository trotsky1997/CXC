// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/pointer_predicate_patterns.hpp>
#include <cx/bool_selector_patterns.hpp>
namespace cx::rt {
// Preserve any cv-qualification of a non-pointer; remove only a top-level
// pointer's cv-qualification and indirection when it is a pointer.
template<class T> struct remove_pointer {
    using type = conditional_t<is_pointer<T>::value,
        typename trait_detail::remove_pointer_impl<remove_cv_t<T>>::type,T>;
};
template<class T> using remove_pointer_t = typename remove_pointer<T>::type;

} // namespace cx::rt

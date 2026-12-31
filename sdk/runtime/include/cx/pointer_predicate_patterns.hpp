// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/value_identity_patterns.hpp>
#include <cx/cv_composition_patterns.hpp>
// Existing exact pointer predicate declarations.
namespace cx::rt {
namespace trait_detail {
template<class T> struct is_pointer_impl : false_type {};
template<class T> struct is_pointer_impl<T*> : true_type {};
}
template<class T> struct is_pointer : trait_detail::is_pointer_impl<remove_cv_t<T>> {};
} // namespace cx::rt

// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/unary_type_predicates.hpp>
// Exact existing reference category composition.
namespace cx::rt {
template<class T> struct is_reference
    : bool_constant<is_lvalue_reference<T>::value || is_rvalue_reference<T>::value> {};

} // namespace cx::rt

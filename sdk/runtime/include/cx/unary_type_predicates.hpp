// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/value_identity_patterns.hpp>
// Existing exact unary type predicates.
namespace cx::rt {
template<class T> struct is_const : false_type {};
template<class T> struct is_const<const T> : true_type {};
template<class T> struct is_lvalue_reference : false_type {};
template<class T> struct is_lvalue_reference<T&> : true_type {};
template<class T> struct is_rvalue_reference : false_type {};
template<class T> struct is_rvalue_reference<T&&> : true_type {};
} // namespace cx::rt

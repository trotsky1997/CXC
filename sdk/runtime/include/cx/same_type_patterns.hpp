// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/value_identity_patterns.hpp>
// Exact declaration-only same-type predicate.
namespace cx::rt {
template<class T, class U> struct is_same : false_type {};
template<class T> struct is_same<T,T> : true_type {};
}

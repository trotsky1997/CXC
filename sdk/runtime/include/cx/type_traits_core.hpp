// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/type_identity_patterns.hpp>
#include <cx/value_identity_patterns.hpp>
#include <cx/bool_selector_patterns.hpp>
#include <cx/same_type_patterns.hpp>
#include <cx/cv_composition_patterns.hpp>
#include <cx/unary_type_predicates.hpp>
#include <cx/reference_or_patterns.hpp>
#include <cx/pointer_predicate_patterns.hpp>
#include <cx/remove_pointer_patterns.hpp>

// Dependency-free elementary type transformations and predicates owned by
// the Native runtime. These are building blocks, not a complete <type_traits>.
namespace cx::rt {





// Delegate to the actual compiler's typed C++ copy/move/destructor
// eligibility analysis, not layout size, aggregate status or a guessed
// whitelist. Complete element type (or cv void) is the trait precondition.
template<class T> struct is_trivially_copyable : bool_constant<__is_trivially_copyable(T)> {};
template<class T> inline constexpr bool is_trivially_copyable_v = is_trivially_copyable<T>::value;

} // namespace cx::rt

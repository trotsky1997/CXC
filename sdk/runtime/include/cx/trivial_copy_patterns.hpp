// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/value_identity_patterns.hpp>
namespace cx::rt {
// Delegate to the actual compiler's typed C++ copy/move/destructor
// eligibility analysis, not layout size, aggregate status or a guessed
// whitelist. Complete element type (or cv void) is the trait precondition.
template<class T> struct is_trivially_copyable : bool_constant<__is_trivially_copyable(T)> {};
template<class T> inline constexpr bool is_trivially_copyable_v = is_trivially_copyable<T>::value;
} // namespace cx::rt

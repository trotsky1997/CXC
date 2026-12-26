// SPDX-License-Identifier: Apache-2.0
#pragma once
// Exact scalar non-type identity patterns shared with type_traits_core.
namespace cx::rt {
template<class T, T V> struct integral_constant {
    static constexpr T value = V;
    using value_type = T;
    using type = integral_constant<T,V>;
    constexpr operator value_type() const noexcept { return value; }
    constexpr value_type operator()() const noexcept { return value; }
};
template<bool V> using bool_constant = integral_constant<bool,V>;
using true_type = bool_constant<true>;
using false_type = bool_constant<false>;

} // namespace cx::rt

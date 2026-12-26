// SPDX-License-Identifier: Apache-2.0
#pragma once
// Exact dependency-free boolean type selectors; no runtime ownership.
namespace cx::rt {
template<bool, class T = void> struct enable_if {};
template<class T> struct enable_if<true,T> { using type = T; };
template<bool B, class T = void> using enable_if_t = typename enable_if<B,T>::type;

template<bool, class T, class F> struct conditional { using type = T; };
template<class T, class F> struct conditional<false,T,F> { using type = F; };
template<bool B, class T, class F> using conditional_t = typename conditional<B,T,F>::type;

} // namespace cx::rt

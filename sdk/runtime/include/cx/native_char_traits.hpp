// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/char_traits_core.hpp>

namespace std {
template<class Char> struct char_traits;
template<> struct char_traits<char> : cx::rt::char_traits_core {};
} // namespace std

// SPDX-License-Identifier: Apache-2.0
#pragma once
// Shared selected string declaration identities only. No default arguments,
// owning string definition, stream catalog, I/O body or storage.
namespace std {
template<class C> struct char_traits;
template<class T> class allocator;
template<class C, class Traits, class Alloc> class basic_string;
} // namespace std

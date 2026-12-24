#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>

namespace cxc { namespace interpret {

// C-locale string collation over symbolic interpreter memory. Bytes are
// compared as unsigned values, independently of the host locale.
Result<int> string_strcoll(Memory& memory, Address left, Address right);

// In the C locale the collation key is the original byte sequence. Returns
// the source length excluding its terminator. When size is nonzero, writes at
// most size - 1 bytes and appends a terminator. A null destination is valid
// when size is zero.
Result<std::size_t> string_strxfrm(Memory& memory, Address destination,
                                   Address source, std::size_t size);

} } // namespace cxc::interpret

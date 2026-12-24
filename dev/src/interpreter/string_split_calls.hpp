#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>

namespace cxc { namespace interpret {

// Symbolic equivalents of strtok_r and strsep. `saveptr` and `stringp` are
// addresses of pointer cells in Memory, not host pointers. A default Address
// (allocation == lowir::kNoId) represents a null pointer.
//
// strtok_r skips leading delimiters and returns no empty tokens. Its cursor is
// private to the supplied saveptr cell. strsep returns empty tokens and updates
// stringp to the character after the delimiter, or to null at the end.
Result<Address> string_strtok_r(Memory& memory, Address source,
                                Address delimiters, Address saveptr);
Result<Address> string_strsep(Memory& memory, Address stringp,
                              Address delimiters);

} } // namespace cxc::interpret

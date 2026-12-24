#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>

namespace cxc { namespace interpret {

// ASCII case-insensitive comparisons over symbolic interpreter memory.
// Scanning never exceeds Memory::byte_limit(). Results are negative, zero,
// or positive according to the first differing folded unsigned byte.
Result<int> string_strcasecmp(Memory& memory, Address left, Address right);
Result<int> string_strncasecmp(Memory& memory, Address left, Address right,
                               std::size_t count);

} } // namespace cxc::interpret

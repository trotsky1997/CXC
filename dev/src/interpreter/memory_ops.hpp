#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>

namespace cxc { namespace interpret {

// All operations are bounded by the explicit byte count/cap and use interpreter
// Memory APIs only. A zero-length operation succeeds without touching addresses.
Result<bool> memory_copy(Memory& memory, Address destination, Address source,
                         std::size_t bytes);
Result<bool> memory_move(Memory& memory, Address destination, Address source,
                         std::size_t bytes);
Result<bool> memory_fill(Memory& memory, Address destination, std::uint8_t value,
                         std::size_t bytes);
Result<int> memory_compare(Memory& memory, Address left, Address right,
                           std::size_t bytes);
Result<std::size_t> memory_strlen(Memory& memory, Address source,
                                  std::size_t max_bytes);

} } // namespace cxc::interpret

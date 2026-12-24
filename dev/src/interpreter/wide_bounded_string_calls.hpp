#pragma once

#include "memory.hpp"

namespace cxc::interpret {

// Bounded wide-string operations. `count` is a number of wide characters.
// Wide characters must be 16 or 32 bits, matching the target ABI.
Result<std::size_t> wide_bounded_length(Memory&, Address, std::size_t count,
                                        unsigned bytes);
Result<int> wide_bounded_compare(Memory&, Address, Address,
                                 std::size_t count, unsigned bytes);
Result<Address> wide_bounded_copy(Memory&, Address destination, Address source,
                                  std::size_t count, unsigned bytes);

} // namespace cxc::interpret

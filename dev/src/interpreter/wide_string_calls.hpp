#pragma once
#include "memory.hpp"

namespace cxc::interpret {
Result<std::size_t> wide_length(Memory&, Address, unsigned bytes);
Result<int> wide_compare(Memory&, Address, Address, unsigned bytes);
Result<Address> wide_find(Memory&, Address, std::uint32_t, unsigned bytes);
Result<Address> wide_copy(Memory&, Address destination, Address source, unsigned bytes);
}


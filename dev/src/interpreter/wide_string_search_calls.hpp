#pragma once

#include "memory.hpp"

namespace cxc::interpret {

Result<Address> wide_wcsrchr(Memory& memory, Address source,
                             std::uint32_t wanted, unsigned bytes);
Result<Address> wide_wcsstr(Memory& memory, Address source, Address needle,
                            unsigned bytes);

} // namespace cxc::interpret

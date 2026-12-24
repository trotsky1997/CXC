#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>
#include <cstdint>

namespace cxc { namespace interpret {

// These helpers operate only on symbolic addresses in interpreter Memory.
// String scans are bounded by Memory::byte_limit().
Result<Address> string_strstr(Memory& memory, Address source, Address needle);
Result<std::size_t> string_strspn(Memory& memory, Address source, Address accept);
Result<std::size_t> string_strcspn(Memory& memory, Address source, Address reject);
Result<Address> string_strpbrk(Memory& memory, Address source, Address accept);
Result<Address> string_strcat(Memory& memory, Address destination, Address source);
Result<Address> string_strncat(Memory& memory, Address destination, Address source,
                               std::size_t count);

} } // namespace cxc::interpret

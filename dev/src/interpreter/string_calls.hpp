#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>
#include <cstdint>

namespace cxc { namespace interpret {

// These helpers implement the supported C string calls within interpreter Memory.
// Scanning is always bounded by Memory::byte_limit().
Result<int> string_strcmp(Memory& memory, Address left, Address right);
Result<int> string_strncmp(Memory& memory, Address left, Address right,
                           std::size_t count);
Result<Address> string_strchr(Memory& memory, Address source, std::uint8_t byte);
Result<Address> string_strrchr(Memory& memory, Address source, std::uint8_t byte);
Result<Address> string_strcpy(Memory& memory, Address destination, Address source);
Result<Address> string_strncpy(Memory& memory, Address destination, Address source,
                               std::size_t count);

} } // namespace cxc::interpret

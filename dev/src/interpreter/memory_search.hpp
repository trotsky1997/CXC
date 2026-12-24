#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>
#include <cstdint>

namespace cxc { namespace interpret {

// Searches operate on symbolic addresses. A successful search with no match
// returns an Address whose allocation is lowir::kNoId. Memory errors propagate
// through Result. A zero-byte search does not access the supplied address.
Result<Address> memory_memchr(Memory& memory, Address source, std::uint8_t value,
                             std::size_t count);
Result<Address> memory_memrchr(Memory& memory, Address source, std::uint8_t value,
                              std::size_t count);

// An empty needle matches at the beginning of the haystack without accessing
// either address. A needle longer than the haystack cannot match.
Result<Address> memory_memmem(Memory& memory, Address haystack,
                             std::size_t haystack_count, Address needle,
                             std::size_t needle_count);

// Copy through the first occurrence of value, inclusive, or count bytes if
// absent. Return the symbolic address immediately after the copied match,
// or a null Address if absent. A zero count accesses neither address.
Result<Address> memory_memccpy(Memory& memory, Address destination,
                              Address source, std::uint8_t value,
                              std::size_t count);

} } // namespace cxc::interpret

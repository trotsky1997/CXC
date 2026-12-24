#pragma once

#include "heap_calls.hpp"

#include <cstddef>

namespace cxc { namespace interpret {

// Allocate a heap-owned copy of a NUL-terminated interpreter string.
Result<Address> string_strdup(Memory& memory, HeapAllocations& heap, Address source);

// Copy at most count bytes and append a NUL. A zero count does not read source.
Result<Address> string_strndup(Memory& memory, HeapAllocations& heap,
                              Address source, std::size_t count);

} } // namespace cxc::interpret

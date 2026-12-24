#pragma once

#include "host_io.hpp"
#include "memory.hpp"
#include <cstddef>

namespace cxc { namespace interpret {

// Read at most size - 1 bytes, including a newline if encountered.
// A successful non-null result is the destination address. EOF before any
// byte returns Address{}. A zero size also returns Address{} without reading.
// For size == 1, write a terminator and return the destination without reading.
// Callback and memory errors are propagated. Earlier writes remain visible.
Result<Address> read_line(Memory& memory, Address destination,
                          std::size_t size, const HostIO::ReadByte& read);

} } // namespace cxc::interpret

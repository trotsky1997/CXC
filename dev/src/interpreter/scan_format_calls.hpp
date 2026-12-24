#pragma once

#include "frame.hpp"
#include <cstddef>
#include <vector>

namespace cxc { namespace interpret {

// Scans a NUL-terminated input string using a NUL-terminated format string.
// Destinations for %d, %u, and %x receive 32-bit integers. %c writes exactly
// its explicit field width (default 1); %s writes at most its explicit width
// and appends a NUL byte. The width for %s includes the maximum input bytes,
// not the appended terminator. Only Address-valued destinations are accepted.
//
// Literal bytes, format whitespace, and %% are supported alongside %d, %u,
// %x, %c, and %s. Unsupported or malformed directives return a typed Error.
// All string reads and destination writes are bounded by Memory's limits.
Result<std::size_t> scan_format_call(Memory& memory, Address source,
                                     Address format,
                                     const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret

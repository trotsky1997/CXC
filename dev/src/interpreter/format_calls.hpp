#pragma once

#include "frame.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace cxc { namespace interpret {

// Formats a NUL-terminated format string stored in interpreter Memory.
// The returned string owns its bytes and never exceeds output_budget.
// Supported conversions are %% and %d, %u, %x, %c, and %s. Decimal width
// and precision are supported for conversions where they are meaningful.
Result<std::string> format_call(Memory& memory, Address format,
                                const std::vector<RuntimeValue>& arguments,
                                std::size_t output_budget);

} } // namespace cxc::interpret

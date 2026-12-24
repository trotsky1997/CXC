#pragma once

#include "number_parse.hpp"

namespace cxc { namespace interpret {

// Bounded C-library-style integer scans for the target's maximum-width types.
// The width is supplied by the target ABI and must be in the range 1 through 64.
// Results contain the target-width bit pattern and the first unconsumed address.
Result<NumberParseResult> number_strtoimax(Memory& memory, Address source,
                                           int base, unsigned intmax_width);
Result<NumberParseResult> number_strtoumax(Memory& memory, Address source,
                                           int base, unsigned uintmax_width);

} } // namespace cxc::interpret

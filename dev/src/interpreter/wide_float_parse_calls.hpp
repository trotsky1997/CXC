#pragma once

#include "float_parse_calls.hpp"

namespace cxc { namespace interpret {

// Target wide units are 2 or 4 bytes, stored little endian.
// Width is the target floating-point width in bits (32 or 64).
// end retains the first unconsumed target address, or source if no conversion occurs.
Result<FloatParseResult> wide_parse_float(Memory& memory, Address source,
                                          unsigned wide_bytes, unsigned width);
Result<FloatParseResult> wide_wcstof(Memory& memory, Address source, unsigned wide_bytes);
Result<FloatParseResult> wide_wcstod(Memory& memory, Address source, unsigned wide_bytes);

} } // namespace cxc::interpret

#pragma once

#include "number_parse.hpp"

namespace cxc::interpret {

// wide_bytes is the target wide character size in bytes (2 or 4).
// long_width and long_long_width are target integer widths in bits.
// Results retain the first unconsumed symbolic address and destination bits.
Result<NumberParseResult> wide_wcstol(Memory&, Address, int base,
                                      unsigned wide_bytes, unsigned long_width);
Result<NumberParseResult> wide_wcstoul(Memory&, Address, int base,
                                       unsigned wide_bytes, unsigned long_width);
Result<NumberParseResult> wide_wcstoll(Memory&, Address, int base,
                                       unsigned wide_bytes, unsigned long_long_width);
Result<NumberParseResult> wide_wcstoull(Memory&, Address, int base,
                                        unsigned wide_bytes, unsigned long_long_width);

} // namespace cxc::interpret

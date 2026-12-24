#include "numeric_scan_calls.hpp"

namespace cxc { namespace interpret {

Result<NumberParseResult> number_strtoimax(Memory& memory, Address source,
                                           int base, unsigned intmax_width) {
    return number_strtoll(memory, source, base, intmax_width);
}

Result<NumberParseResult> number_strtoumax(Memory& memory, Address source,
                                           int base, unsigned uintmax_width) {
    return number_strtoull(memory, source, base, uintmax_width);
}

} } // namespace cxc::interpret

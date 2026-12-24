#pragma once

#include "memory.hpp"
#include <cstddef>
#include <cstdint>

namespace cxc { namespace interpret {

enum class NumberParseStatus {
    ok,
    no_conversion,
    out_of_range,
    invalid_base,
    invalid_width
};

struct NumberParseResult {
    NumberParseStatus status = NumberParseStatus::no_conversion;
    // The destination-width bit pattern. Signed values use two's complement.
    std::uint64_t bits = 0;
    // First unconsumed byte, or the original source if no digits were consumed.
    Address end{};
};

// Width is the declared target width in bits, from 1 through 64.
// Memory failures are returned through Result. Range errors retain the end
// address and return the saturated destination value in bits.
// The scan is bounded by Memory::byte_limit().
Result<NumberParseResult> parse_signed_integer(Memory& memory, Address source,
                                                int base, unsigned width);
Result<NumberParseResult> parse_unsigned_integer(Memory& memory, Address source,
                                                  int base, unsigned width);

// C library style entry points. The caller supplies the target ABI width.
Result<NumberParseResult> number_atoi(Memory& memory, Address source, unsigned int_width = 32);
Result<NumberParseResult> number_strtol(Memory& memory, Address source, int base, unsigned long_width);
Result<NumberParseResult> number_strtoll(Memory& memory, Address source, int base, unsigned long_long_width);
Result<NumberParseResult> number_strtoul(Memory& memory, Address source, int base, unsigned long_width);
Result<NumberParseResult> number_strtoull(Memory& memory, Address source, int base, unsigned long_long_width);

} } // namespace cxc::interpret

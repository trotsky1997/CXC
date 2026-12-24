#pragma once

#include "memory.hpp"

namespace cxc { namespace interpret {

enum class FloatParseStatus {
    ok,
    no_conversion,
    out_of_range,
    invalid_width
};

struct FloatParseResult {
    FloatParseStatus status = FloatParseStatus::no_conversion;
    // Target floating-point Scalar (F32 or F64).
    Scalar value{};
    // First unconsumed byte, or the original source if no conversion occurred.
    Address end{};
};

// Parses a bounded C-locale floating-point prefix from symbolic memory. The
// width is the target floating type width (32 or 64). Memory access failures
// are returned through Result; a scan that reaches the memory byte limit
// without a terminator or conversion boundary returns ErrorCode::bounds.
Result<FloatParseResult> parse_float(Memory& memory, Address source, unsigned width);

// C library style strtof/strtod entry points. These operate on symbolic
// addresses and never expose or dereference host pointers.
Result<FloatParseResult> number_strtof(Memory& memory, Address source);
Result<FloatParseResult> number_strtod(Memory& memory, Address source);

} } // namespace cxc::interpret

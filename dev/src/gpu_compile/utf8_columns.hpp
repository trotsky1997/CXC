#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Flags describe the byte at the corresponding source offset. A valid
// multibyte scalar has one scalar_lead flag followed by continuation flags.
// Every byte that cannot participate in a valid UTF-8 scalar has invalid set.
enum Utf8ByteFlag : std::uint8_t {
    utf8_scalar_lead = 1u << 0,
    utf8_continuation = 1u << 1,
    utf8_invalid = 1u << 2
};

struct Utf8Columns {
    std::vector<std::uint8_t> flags;
    // One-based source line and scalar column for each byte. All bytes of a
    // valid multibyte scalar share its column. An invalid byte occupies one
    // column. CRLF is one line break; both bytes map to the preceding line's
    // final column, and the following byte starts at column one on the next line.
    std::vector<std::uint32_t> lines;
    std::vector<std::uint32_t> columns;
};

Outcome<Utf8Columns> utf8_columns_cpu(const std::string& source);
Outcome<Utf8Columns> utf8_columns_gpu(const std::string& source);
Outcome<Utf8Columns> utf8_columns(const std::string& source, Device requested);

} } // namespace cxc::gpu_compile

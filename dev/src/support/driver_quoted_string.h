// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include "utf8_prefix_length.h"
#include "quoted_byte_runs.h"

namespace cxc::support {
// The actual driver snapshots at most four source bytes for the existing
// verified prefix decoder. ASCII remains the same hot path.
inline std::size_t utf8_length(const std::string& value, std::size_t i)
{
    if (i >= value.size()) return 0;
    const unsigned char first = value[i];
    if (first < 0x80) return 1; // preserve the hot ASCII path, no snapshot
    const std::size_t remaining = value.size() - i;
    const unsigned available = remaining < 4 ? static_cast<unsigned>(remaining) : 4;
    const unsigned char bytes[4] = {first,
        available > 1 ? static_cast<unsigned char>(value[i+1]) : static_cast<unsigned char>(0),
        available > 2 ? static_cast<unsigned char>(value[i+2]) : static_cast<unsigned char>(0),
        available > 3 ? static_cast<unsigned char>(value[i+3]) : static_cast<unsigned char>(0)};
    return utf8_prefix_length(bytes, available);
}

inline std::string quoted(const std::string& value) {
    std::string result;
    auto emit = [&](const char* bytes,std::size_t count) {
        result.append(bytes,count);
        return true;
    };
    auto width = [&](std::size_t i) { return utf8_length(value,i); };
    if (!emit_quoted_bytes(emit,value.data(),value.size(),QuoteControls::unicode_all,width))
        __builtin_trap(); // owned stable bytes and exact bounded width
    return result;
}
} // namespace cxc::support

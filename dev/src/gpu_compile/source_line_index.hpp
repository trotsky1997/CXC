#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// All offsets are byte offsets into the original source. Ranges are half-open.
struct SourceLine {
    std::size_t begin = 0;
    std::size_t end = 0;   // First byte of the line terminator, or source.size().
    std::size_t next = 0;  // First byte after the terminator, or source.size().
};

// One record per logical line. Empty input has one empty line. A terminating
// newline creates a final empty line. CRLF is one terminator; lone CR and LF
// are also terminators. UTF-8 is treated as bytes without decoding.
using SourceLineIndex = std::vector<SourceLine>;

namespace source_line_detail {

// A flag is set on the last byte of each terminator. In particular, the CR
// of a CRLF is unflagged even when the LF is in a different CUDA block.
inline std::uint8_t break_flag(const char* source, std::size_t size,
                               std::size_t i) noexcept {
    if (source[i] == '\n') return 1;
    if (source[i] == '\r' && (i + 1 == size || source[i + 1] != '\n')) return 1;
    return 0;
}

// Flags are produced internally by the CPU loop or CUDA kernel. Walking them
// in byte order gives deterministic records without a device-side sort.
inline SourceLineIndex collect_lines(const std::string& source,
                                     const std::vector<std::uint8_t>& flags) {
    SourceLineIndex lines;
    std::size_t begin = 0;
    for (std::size_t i = 0; i < flags.size(); ++i) {
        if (!flags[i]) continue;
        std::size_t end = i;
        if (source[i] == '\n' && i > 0 && source[i - 1] == '\r') --end;
        const std::size_t next = i + 1;
        lines.push_back(SourceLine{begin, end, next});
        begin = next;
    }
    lines.push_back(SourceLine{begin, source.size(), source.size()});
    return lines;
}

} // namespace source_line_detail

inline Outcome<SourceLineIndex> source_line_index_cpu(const std::string& source) {
    Outcome<SourceLineIndex> result;
    result.used = Device::cpu;
    std::vector<std::uint8_t> flags(source.size());
    for (std::size_t i = 0; i < source.size(); ++i)
        flags[i] = source_line_detail::break_flag(source.data(), source.size(), i);
    result.value = source_line_detail::collect_lines(source, flags);
    return result;
}

// Implemented in source_line_index.cu. CUDA failures are returned in error.
Outcome<SourceLineIndex> source_line_index_gpu(const std::string& source);

} } // namespace cxc::gpu_compile

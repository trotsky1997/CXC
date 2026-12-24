#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Flags refer to physical source bytes. A single-byte run carries both flags.
enum HorizontalWhitespaceFlag : std::uint8_t {
    horizontal_run_begin = 1u << 0,
    horizontal_run_end   = 1u << 1
};

struct HorizontalWhitespaceRuns {
    // One entry per physical byte, including NUL and non-ASCII bytes.
    // Only ASCII space and horizontal tab participate in runs.
    std::vector<std::uint8_t> flags;
};

// No source transformation is performed. CR, LF, backslash, vertical tab,
// form feed and all non-ASCII bytes terminate runs and receive zero flags.
Outcome<HorizontalWhitespaceRuns> horizontal_whitespace_runs_cpu(const std::string& source);
Outcome<HorizontalWhitespaceRuns> horizontal_whitespace_runs_gpu(const std::string& source);
Outcome<HorizontalWhitespaceRuns> horizontal_whitespace_runs(const std::string& source,
                                                            Device requested);

namespace horizontal_whitespace_detail {

#ifdef __CUDACC__
#define CXC_HORIZONTAL_HD __host__ __device__
#else
#define CXC_HORIZONTAL_HD
#endif

CXC_HORIZONTAL_HD inline bool horizontal_byte(char c) noexcept {
    return c == ' ' || c == '\t';
}

// Precondition: i < n. Neighbors are physical bytes, including at boundaries.
CXC_HORIZONTAL_HD inline std::uint8_t classify_byte(const char* source,
                                                     std::size_t n,
                                                     std::size_t i) noexcept {
    if (!horizontal_byte(source[i])) return 0;
    std::uint8_t flags = 0;
    if (i == 0 || !horizontal_byte(source[i - 1])) flags |= horizontal_run_begin;
    if (i == n - 1 || !horizontal_byte(source[i + 1])) flags |= horizontal_run_end;
    return flags;
}

#undef CXC_HORIZONTAL_HD

} // namespace horizontal_whitespace_detail
} } // namespace cxc::gpu_compile

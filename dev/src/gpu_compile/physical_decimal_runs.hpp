#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace cxc { namespace gpu_compile {

// Half-open physical byte offsets [begin, end).
using PhysicalDecimalRun = std::pair<std::uint32_t, std::uint32_t>;

struct PhysicalDecimalRuns {
    std::vector<PhysicalDecimalRun> runs;
};

// Projects maximal runs of ASCII '0' through '9' without interpreting them
// as language tokens or transforming the source. The source size must fit in
// uint32_t so that every endpoint, including source.size(), is representable.
Outcome<PhysicalDecimalRuns> physical_decimal_runs_cpu(const std::string& source);
Outcome<PhysicalDecimalRuns> physical_decimal_runs_gpu(const std::string& source);
Outcome<PhysicalDecimalRuns> physical_decimal_runs(const std::string& source,
                                                  Device requested);

namespace physical_decimal_detail {

#ifdef __CUDACC__
#define CXC_DECIMAL_HD __host__ __device__
#else
#define CXC_DECIMAL_HD
#endif

constexpr std::uint8_t run_begin = 1u << 0;
constexpr std::uint8_t run_end = 1u << 1;

CXC_DECIMAL_HD inline bool decimal_byte(char c) noexcept {
    return c >= '0' && c <= '9';
}

// Precondition: i < n. Both neighbors are read from the physical source,
// including when a run crosses a CUDA block boundary.
CXC_DECIMAL_HD inline std::uint8_t classify_byte(const char* source,
                                                std::size_t n,
                                                std::size_t i) noexcept {
    if (!decimal_byte(source[i])) return 0;
    std::uint8_t flags = 0;
    if (i == 0 || !decimal_byte(source[i - 1])) flags |= run_begin;
    if (i == n - 1 || !decimal_byte(source[i + 1])) flags |= run_end;
    return flags;
}

#undef CXC_DECIMAL_HD

bool valid_source_size(std::size_t size) noexcept;

// Collect boundary flags in physical order. Reject inconsistent boundaries.
bool collect_runs(const std::vector<std::uint8_t>& flags,
                  PhysicalDecimalRuns& result);

} // namespace physical_decimal_detail
} } // namespace cxc::gpu_compile

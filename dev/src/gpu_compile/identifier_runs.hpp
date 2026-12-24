#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// One classification per source byte, supplied by the frontend. These values
// describe candidate identifier parts. The frontend remains responsible for
// Unicode validity, universal character names, and C++ identifier grammar.
enum class IdentifierByte : std::uint8_t {
    other,
    ascii_part,
    utf8_lead,
    utf8_continuation
};

// Half-open byte offsets into the supplied classification vector.
struct IdentifierRun {
    std::size_t begin = 0;
    std::size_t end = 0;
};

struct IdentifierRuns {
    std::size_t byte_count = 0;
    std::vector<IdentifierRun> runs;
};

// The vector size bounds all reads. A continuation is included when it
// follows a lead through zero, one, or two other continuation bytes.
// Orphan continuations are excluded. Adjacent included bytes form one run.
IdentifierRuns identifier_runs_cpu(const std::vector<IdentifierByte>& classes);

// Reports CUDA failures through Outcome::error. Successful results own all
// metadata and remain valid after the input and CUDA allocations are released.
Outcome<IdentifierRuns> identifier_runs_gpu(
    const std::vector<IdentifierByte>& classes);

// Automatic selection attempts CUDA and falls back to the CPU on CUDA failure.
Outcome<IdentifierRuns> identifier_runs(
    const std::vector<IdentifierByte>& classes, Device requested);

} } // namespace cxc::gpu_compile

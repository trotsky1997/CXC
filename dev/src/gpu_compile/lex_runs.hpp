#pragma once

#include "stages.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class RunKind : std::uint8_t { identifier_part, space, newline, opaque };

// Compute starts of lexical runs from compiler-owned byte classifications.
std::vector<std::uint8_t> boundary_flags(const std::vector<ByteClass>& classes);

// Uses the GPU when available; failure is reported in Outcome::error.
Outcome<std::vector<std::uint8_t>> boundary_flags_gpu(
    const std::vector<ByteClass>& classes);

} } // namespace cxc::gpu_compile

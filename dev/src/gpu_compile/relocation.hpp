#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class RelocationKind : std::uint8_t {
    absolute64 = 0,
    signed_pc_relative32 = 1,
    pc_relative64 = 2,
    absolute32 = 3,
    signed_absolute32 = 4
};

struct RelocationInput {
    // Explicit numeric symbol value and section-relative relocation place.
    std::uint64_t symbol_value = 0;
    std::uint64_t place_offset = 0;
    std::int64_t addend = 0;
    RelocationKind kind = RelocationKind::absolute64;
};

struct BytePatch {
    std::uint64_t offset = 0;
    std::uint8_t size = 0;
    std::uint8_t bytes[8] = {};
};

struct RelocationResult {
    std::vector<BytePatch> patches;
    // Original input index for each patch, after sorting by section offset.
    std::vector<std::uint32_t> input_indices;
};

// Each output is independent and encoded little-endian. Inputs are ordered by
// place_offset. P is section_address + place_offset. Patch ranges must not
// overlap, even when their starting offsets differ. This is a numeric lowered
// relocation stage. Object-format symbol discovery stays in the object reader.
// pc_relative64 encodes the full uint64 S+A-P bit pattern, including a negative
// displacement's two's-complement bits. The existing S+A/P overflow boundary
// is retained before that final subtraction.
// absolute32 requires a zero-extended 32-bit S+A. signed_absolute32 accepts
// sign-extended 32-bit S+A bit patterns and representable negative sums.
Outcome<RelocationResult> relocate_cpu(const std::vector<RelocationInput>&,
                                       std::size_t section_size,
                                       std::uint64_t section_address = 0);
Outcome<RelocationResult> relocate_gpu(const std::vector<RelocationInput>&,
                                       std::size_t section_size,
                                       std::uint64_t section_address = 0);
Outcome<RelocationResult> relocate(const std::vector<RelocationInput>&,
                                   std::size_t section_size, Device requested,
                                   std::uint64_t section_address = 0);

// Applies an already computed patch set to the supplied section. All ranges
// are checked before the first byte is changed. Errors leave the section intact.
bool apply_relocation_patches(std::vector<std::uint8_t>& section,
                              const RelocationResult&, std::string& error);

} } // namespace cxc::gpu_compile

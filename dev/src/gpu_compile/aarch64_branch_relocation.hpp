#pragma once

#include "relocation.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class AArch64BranchRelocationKind : std::uint8_t {
    call26,
    jump26
};

struct AArch64BranchRelocationInput {
    std::uint64_t symbol_value = 0;
    std::uint64_t place_offset = 0;
    std::int64_t addend = 0;
    AArch64BranchRelocationKind kind = AArch64BranchRelocationKind::call26;
};

// Calculates CALL26/JUMP26 instruction patches. Each input addresses one
// little-endian 4-byte instruction in the supplied section. P is
// section_address + place_offset, and the branch displacement is S + A - P.
// Inputs may be unsorted; patches and input_indices are returned in ascending
// place_offset order, matching relocate_cpu's result contract.
Outcome<RelocationResult> relocate_aarch64_branches(
    const std::vector<AArch64BranchRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address = 0);

// Calculates and applies all branch patches atomically. On failure, section
// is unchanged and error contains a deterministic diagnostic.
bool apply_aarch64_branch_relocations(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64BranchRelocationInput>& inputs,
    std::uint64_t section_address,
    std::string& error);

} } // namespace cxc::gpu_compile

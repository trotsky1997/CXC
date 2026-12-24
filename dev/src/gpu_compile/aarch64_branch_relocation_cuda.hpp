#pragma once

#include "aarch64_branch_relocation.hpp"

namespace cxc { namespace gpu_compile {

// CUDA batch equivalent of relocate_aarch64_branches. CPU preflight checks
// row kinds, alignment, section bounds, overlap, and BL/B instruction opcodes;
// the CUDA kernel calculates S+A-P and encodes each independent local patch.
// Results retain the CPU API's place_offset ordering and original input indices.
// Requires a CUDA-enabled build; no CPU fallback is performed by this entry point.
Outcome<RelocationResult> relocate_aarch64_branches_gpu(
    const std::vector<AArch64BranchRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address = 0);

// Computes the complete patch set before applying it. On any preflight, CUDA,
// arithmetic, or patch-application failure, section remains unchanged.
bool apply_aarch64_branch_relocations_gpu(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64BranchRelocationInput>& inputs,
    std::uint64_t section_address,
    std::string& error);

} } // namespace cxc::gpu_compile

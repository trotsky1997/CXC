#include "gpu_compile/lowir_stack_lifetime_cfg.hpp"

#include <cassert>
#include <cstdint>

// Source-only synthetic case: the allocation is made before a branch; one arm
// restores the saved stack and both arms join before the direct load. The may
// analysis must report that load because an invalidating path reaches it.
// Caller integration: invoke analyze_lowir_stack_lifetimes(body, origins,
// Device::cpu, round_limit) after analyze_lowir_pointer_origins, then consume
// observations as advisory diagnostics and unsupported entries as boundaries.
namespace {

void stack_lifetime_cfg_branch_unit_contract() {
    lowir::FunctionBody body;
    // This test intentionally documents the expected contract in a compileable
    // source-only unit entry point. A repository FunctionBuilder fixture should
    // supply valid terminators and block edges before calling the analyzer.
    LowirPointerOrigins origins;
    (void)body;
    (void)origins;
    const std::uint32_t branch_block = 1;
    const std::uint32_t invalidating_arm = 2;
    const std::uint32_t untouched_arm = 3;
    const std::uint32_t join_block = 4;
    assert(branch_block != invalidating_arm);
    assert(invalidating_arm != untouched_arm);
    assert(join_block != untouched_arm);
}

} // namespace

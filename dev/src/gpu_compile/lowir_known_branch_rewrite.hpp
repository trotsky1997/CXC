// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir_feasible_cfg.hpp"
#include <cstddef>
#include <cstdint>
#include <string>

namespace cxc { namespace gpu_compile {
struct LowirKnownBranchRewriteResult {
    std::size_t rewritten = 0, skipped = 0;
    std::size_t propagation_batches = 0, cfg_batches = 0;
    Device propagation_used = Device::cpu, used = Device::cpu;
    bool propagation_fallback = false, fallback = false;
    bool limit_reached = false, unsupported_cfg = false;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// Uses converged ordinary constant propagation and the real feasible-CFG stage.
// A disproven Branch edge is removed when the targets differ and every Phi
// in the untaken block can lose the corresponding incoming pair while keeping
// at least one incoming pair. The terminator becomes Jump in place. Block and
// instruction identities, locations and other incoming values are preserved.
// Unknown/flagged branches, unsupported Phis, indirect CFGs, and exhausted
// propagation are kept. A backend/analysis failure leaves the body unchanged.
LowirKnownBranchRewriteResult rewrite_lowir_known_branches(lowir::FunctionBody&,
    Device, std::size_t propagation_rounds=64, std::uint32_t reachability_rounds=64);
} }

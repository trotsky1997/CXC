// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir_use_def.hpp"
#include <cstddef>
#include <string>

namespace cxc { namespace gpu_compile {
struct LowirDeadValueRewriteResult {
    std::size_t rewritten = 0;
    // Unused definitions retained because they are outside the safe whitelist.
    std::size_t skipped = 0;
    Device used = Device::cpu;
    bool fallback = false;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// One use-def snapshot, one sweep. Removes only unused, unflagged Const/Copy/
// Addr and nontrapping integer Add/Sub/Mul/And/Or/Xor definitions. It does not
// delete loads, calls, allocations, div/shift, Phi or Select instructions.
// Stable instruction/temp ids and debug records are retained; only placement
// links change, through the optimizer's normal unlink_after operation.
// A lowering/backend failure leaves this body unchanged.
LowirDeadValueRewriteResult rewrite_lowir_dead_values(lowir::FunctionBody&, Device);
} }

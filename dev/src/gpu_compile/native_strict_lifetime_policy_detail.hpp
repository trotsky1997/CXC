// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_strict_lifetime_policy.hpp"

namespace cxc::gpu_compile::detail {
// Shared real policy projection for standalone observations. Detector input
// belongs to the separately inventoried body-analysis adapter.
void complete_standalone_stack_epoch_policy(
    NativeStrictLifetimeFunctionReport& report,
    const std::vector<LowirStackEpochAccess>& epochs,
    lowir::SymbolId symbol,
    const std::string& function_name,
    const std::string& source_file,
    lowir::DebugLocation location);
}

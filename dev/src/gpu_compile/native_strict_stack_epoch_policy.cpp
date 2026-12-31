// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_lifetime_policy_detail.hpp"

namespace cxc { namespace gpu_compile {

NativeStrictLifetimeFunctionReport evaluate_native_strict_stack_epochs(
    const lowir::FunctionBody& body,
    lowir::SymbolId symbol,
    const std::string& function_name,
    const std::string& source_file,
    lowir::DebugLocation location)
{
    NativeStrictLifetimeFunctionReport report;
    report.symbol = symbol;
    report.name = function_name;
    report.source_file = source_file;
    report.location = location;

    const std::vector<LowirStackEpochAccess> epochs =
        lowir_stack_epoch_accesses(body);
    detail::complete_standalone_stack_epoch_policy(
        report, epochs, symbol, function_name, source_file, location);
    return report;
}

}} // namespace cxc::gpu_compile

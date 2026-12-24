#pragma once

#include "gpu_compile/lowir_facts.hpp"
#include "gpu_compile/lowir_stack_epochs.hpp"
#include "gpu_compile/lowir_stack_lifetime_cfg.hpp"
#include "lowir/program.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class StrictLifetimeRuleId : std::uint8_t {
    proven_direct_access_after_restore,
    may_invalid_cfg_access_after_restore,
    unsupported_indirect_jump,
    unsupported_malformed_block_chain,
    unsupported_untracked_restore,
    unsupported_unknown_or_derived_address,
    unsupported_analysis_incomplete
};

enum class StrictLifetimeStatus : std::uint8_t {
    safe_verified,
    proven_violation,
    advisory_only,
    unsupported
};

enum class StrictLifetimeFindingKind : std::uint8_t {
    proven_violation,
    advisory,
    unsupported
};

enum class StrictLifetimeAccessKind : std::uint8_t {
    unknown,
    load,
    store
};

struct StrictLifetimeFinding {
    StrictLifetimeFindingKind kind = StrictLifetimeFindingKind::unsupported;
    StrictLifetimeRuleId rule = StrictLifetimeRuleId::unsupported_analysis_incomplete;
    std::string rule_code;
    lowir::SymbolId function_symbol = lowir::kNoId;
    std::string function_name;
    lowir::BlockId block = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId address_temp = lowir::kNoId;
    lowir::InstId allocation = lowir::kNoId;
    lowir::InstId restore = lowir::kNoId;
    StrictLifetimeAccessKind access = StrictLifetimeAccessKind::unknown;
    lowir::DebugLocation location{};
    std::string source_file;
    bool exact_epoch_known = false;
    bool cfg_corroborated = false;
    std::string detail;
};

struct NativeStrictLifetimeFunctionReport {
    lowir::SymbolId symbol = lowir::kNoId;
    lowir::SignatureId signature = lowir::kNoId;
    std::string name;
    std::string object_name;
    std::string source_file;
    lowir::DebugLocation location{};
    StrictLifetimeStatus status = StrictLifetimeStatus::unsupported;
    bool lifetime_guarantee = false;
    std::size_t proven_violation_count = 0;
    std::size_t advisory_count = 0;
    std::size_t unsupported_count = 0;
    std::vector<StrictLifetimeFinding> findings;
};

struct NativeStrictLifetimePolicyResult {
    Device requested = Device::cpu;
    StrictLifetimeStatus status = StrictLifetimeStatus::unsupported;
    bool lifetime_guarantee = false;
    bool facts_complete = false;
    std::size_t proven_violation_count = 0;
    std::size_t advisory_count = 0;
    std::size_t unsupported_count = 0;
    std::vector<NativeStrictLifetimeFunctionReport> functions;
};

/// Returns the stable canonical rule identifier string for a strict lifetime rule.
const char* strict_lifetime_rule_code(StrictLifetimeRuleId rule) noexcept;

/// Evaluates strict local stack lifetime safety policy for a single function's
/// precomputed LowIR facts without modifying IR or issuing false guarantees.
NativeStrictLifetimeFunctionReport evaluate_native_strict_lifetime_policy(
    const LowirFunctionFacts& facts);

/// Evaluates strict local stack lifetime safety policy across all functions in
/// an analyzed LowirFacts summary.
NativeStrictLifetimePolicyResult evaluate_native_strict_lifetime_policy(
    const LowirFacts& facts);

/// Evaluates intra-block straight-line stack epoch accesses directly on a LowIR
/// FunctionBody. Proven violations fail strictly; absence of intra-block
/// findings remains unsupported because CFG paths and derived pointers are not
/// covered by straight-line epoch analysis alone.
NativeStrictLifetimeFunctionReport evaluate_native_strict_stack_epochs(
    const lowir::FunctionBody& body,
    lowir::SymbolId symbol = lowir::kNoId,
    const std::string& function_name = {},
    const std::string& source_file = {},
    lowir::DebugLocation location = {});

}} // namespace cxc::gpu_compile

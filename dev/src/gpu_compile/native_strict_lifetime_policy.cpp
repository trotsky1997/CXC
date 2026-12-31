#include "gpu_compile/native_strict_lifetime_policy_detail.hpp"

#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

StrictLifetimeAccessKind map_epoch_access(StackAccessKind access) noexcept
{
    switch (access) {
    case StackAccessKind::load:
        return StrictLifetimeAccessKind::load;
    case StackAccessKind::store:
        return StrictLifetimeAccessKind::store;
    }
    return StrictLifetimeAccessKind::unknown;
}

StrictLifetimeAccessKind map_cfg_access(StackLifetimeAccessKind access) noexcept
{
    switch (access) {
    case StackLifetimeAccessKind::load:
        return StrictLifetimeAccessKind::load;
    case StackLifetimeAccessKind::store:
        return StrictLifetimeAccessKind::store;
    }
    return StrictLifetimeAccessKind::unknown;
}

StrictLifetimeRuleId map_unsupported_rule(StackLifetimeUnsupportedKind kind) noexcept
{
    switch (kind) {
    case StackLifetimeUnsupportedKind::indirect_jump:
        return StrictLifetimeRuleId::unsupported_indirect_jump;
    case StackLifetimeUnsupportedKind::malformed_block_chain:
        return StrictLifetimeRuleId::unsupported_malformed_block_chain;
    case StackLifetimeUnsupportedKind::untracked_restore:
        return StrictLifetimeRuleId::unsupported_untracked_restore;
    case StackLifetimeUnsupportedKind::unknown_or_derived_address:
        return StrictLifetimeRuleId::unsupported_unknown_or_derived_address;
    }
    return StrictLifetimeRuleId::unsupported_analysis_incomplete;
}

const char* unsupported_detail_text(StackLifetimeUnsupportedKind kind) noexcept
{
    switch (kind) {
    case StackLifetimeUnsupportedKind::indirect_jump:
        return "CFG stack lifetime analysis encountered an indirect jump";
    case StackLifetimeUnsupportedKind::malformed_block_chain:
        return "CFG stack lifetime analysis encountered a malformed block chain";
    case StackLifetimeUnsupportedKind::untracked_restore:
        return "StackRestore uses an untracked checkpoint/epoch";
    case StackLifetimeUnsupportedKind::unknown_or_derived_address:
        return "Access uses an unknown or derived address that cannot be proven";
    }
    return "Unsupported stack lifetime construct";
}

bool stage_is_trusted(const FactStage& stage, bool no_observations) noexcept
{
    if (stage.fallback) return false;
    // The producer deliberately represents proven no-work as empty, with
    // completed=false. Never confuse an absent/error stage with that outcome,
    // or accept contradictory empty metadata if observations actually exist.
    if (stage.state == FactState::empty)
        return no_observations && stage.message.empty();
    return stage.state == FactState::computed && stage.attempted && stage.completed;
}

bool has_complete_access_ids(lowir::InstId instruction,
                             lowir::TempId address_temp,
                             lowir::InstId allocation,
                             lowir::InstId restore,
                             lowir::BlockId block) noexcept
{
    return instruction != lowir::kNoId && address_temp != lowir::kNoId &&
           allocation != lowir::kNoId && restore != lowir::kNoId &&
           block != lowir::kNoId;
}

const std::string& pick_source_file(const std::string& primary,
                                    const std::string& fallback) noexcept
{
    return primary.empty() ? fallback : primary;
}

StrictLifetimeFinding make_finding(StrictLifetimeFindingKind kind,
                                   StrictLifetimeRuleId rule,
                                   lowir::SymbolId symbol,
                                   const std::string& function_name,
                                   lowir::DebugLocation location,
                                   const std::string& source_file,
                                   std::string detail)
{
    StrictLifetimeFinding finding;
    finding.kind = kind;
    finding.rule = rule;
    finding.rule_code = strict_lifetime_rule_code(rule);
    finding.function_symbol = symbol;
    finding.function_name = function_name;
    finding.location = std::move(location);
    finding.source_file = source_file;
    finding.detail = std::move(detail);
    return finding;
}

void append_finding(NativeStrictLifetimeFunctionReport& report,
                    StrictLifetimeFinding finding)
{
    switch (finding.kind) {
    case StrictLifetimeFindingKind::proven_violation:
        ++report.proven_violation_count;
        break;
    case StrictLifetimeFindingKind::advisory:
        ++report.advisory_count;
        break;
    case StrictLifetimeFindingKind::unsupported:
        ++report.unsupported_count;
        break;
    }
    report.findings.push_back(std::move(finding));
}

StrictLifetimeFinding* find_matching_proven_epoch(
    std::vector<StrictLifetimeFinding>& findings,
    const LowirStackLifetimeObservation& obs) noexcept
{
    const StrictLifetimeAccessKind access = map_cfg_access(obs.access);
    for (auto& finding : findings) {
        if (finding.kind != StrictLifetimeFindingKind::proven_violation ||
            !finding.exact_epoch_known) {
            continue;
        }
        if (finding.block == obs.block && finding.instruction == obs.instruction &&
            finding.address_temp == obs.address_temp &&
            finding.allocation == obs.allocation &&
            finding.restore == obs.restore && finding.access == access) {
            return &finding;
        }
    }
    return nullptr;
}

void finalize_function_status(NativeStrictLifetimeFunctionReport& report) noexcept
{
    if (report.proven_violation_count > 0) {
        report.status = StrictLifetimeStatus::proven_violation;
        report.lifetime_guarantee = false;
        return;
    }
    if (report.unsupported_count > 0) {
        report.status = StrictLifetimeStatus::unsupported;
        report.lifetime_guarantee = false;
        return;
    }
    if (report.advisory_count > 0) {
        report.status = StrictLifetimeStatus::advisory_only;
        report.lifetime_guarantee = false;
        return;
    }
    report.status = StrictLifetimeStatus::safe_verified;
    report.lifetime_guarantee = true;
}

void append_epoch_accesses(NativeStrictLifetimeFunctionReport& report,
                           const std::vector<LowirStackEpochAccess>& epochs,
                           lowir::SymbolId symbol,
                           const std::string& function_name,
                           const std::string& source_file)
{
    for (const auto& epoch : epochs) {
        if (!has_complete_access_ids(epoch.instruction, epoch.address_temp,
                                     epoch.allocation, epoch.restore, epoch.block)) {
            StrictLifetimeFinding finding = make_finding(
                StrictLifetimeFindingKind::unsupported,
                StrictLifetimeRuleId::unsupported_analysis_incomplete, symbol,
                function_name, epoch.location, source_file,
                "Intra-block stack epoch record is missing required IR identifiers");
            finding.block = epoch.block;
            finding.instruction = epoch.instruction;
            finding.address_temp = epoch.address_temp;
            finding.allocation = epoch.allocation;
            finding.restore = epoch.restore;
            finding.access = map_epoch_access(epoch.access);
            append_finding(report, std::move(finding));
            continue;
        }

        StrictLifetimeFinding finding = make_finding(
            StrictLifetimeFindingKind::proven_violation,
            StrictLifetimeRuleId::proven_direct_access_after_restore, symbol,
            function_name, epoch.location, source_file,
            "Direct stack allocation access occurs after stack restore in the same "
            "straight-line block with a known invalid exact epoch");
        finding.block = epoch.block;
        finding.instruction = epoch.instruction;
        finding.address_temp = epoch.address_temp;
        finding.allocation = epoch.allocation;
        finding.restore = epoch.restore;
        finding.access = map_epoch_access(epoch.access);
        finding.exact_epoch_known = true;
        append_finding(report, std::move(finding));
    }
}

void check_stage_completeness(NativeStrictLifetimeFunctionReport& report,
                              const LowirFunctionFacts& facts)
{
    if (!stage_is_trusted(facts.stack_lifetime_stage,
                          facts.stack_lifetime.observations.empty() &&
                          facts.stack_lifetime.unsupported.empty())) {
        std::string detail =
            "CFG stack lifetime analysis stage did not complete cleanly";
        if (!facts.stack_lifetime_stage.message.empty()) {
            detail += ": ";
            detail += facts.stack_lifetime_stage.message;
        }
        append_finding(
            report,
            make_finding(StrictLifetimeFindingKind::unsupported,
                         StrictLifetimeRuleId::unsupported_analysis_incomplete,
                         facts.symbol, facts.name, facts.location,
                         facts.source_file, std::move(detail)));
    }

    if (!stage_is_trusted(facts.pointer_origin_stage, facts.pointer_origins.rows.empty() &&
                          facts.pointer_dereferences.empty())) {
        std::string detail =
            "Pointer-origin analysis stage did not complete cleanly";
        if (!facts.pointer_origin_stage.message.empty()) {
            detail += ": ";
            detail += facts.pointer_origin_stage.message;
        }
        append_finding(
            report,
            make_finding(StrictLifetimeFindingKind::unsupported,
                         StrictLifetimeRuleId::unsupported_analysis_incomplete,
                         facts.symbol, facts.name, facts.location,
                         facts.source_file, std::move(detail)));
    }
}

StrictLifetimeStatus combine_status(StrictLifetimeStatus current,
                                    StrictLifetimeStatus next) noexcept
{
    if (current == StrictLifetimeStatus::proven_violation ||
        next == StrictLifetimeStatus::proven_violation) {
        return StrictLifetimeStatus::proven_violation;
    }
    if (current == StrictLifetimeStatus::unsupported ||
        next == StrictLifetimeStatus::unsupported) {
        return StrictLifetimeStatus::unsupported;
    }
    if (current == StrictLifetimeStatus::advisory_only ||
        next == StrictLifetimeStatus::advisory_only) {
        return StrictLifetimeStatus::advisory_only;
    }
    return StrictLifetimeStatus::safe_verified;
}

} // namespace

const char* strict_lifetime_rule_code(StrictLifetimeRuleId rule) noexcept
{
    switch (rule) {
    case StrictLifetimeRuleId::proven_direct_access_after_restore:
        return "lowir.stack_lifetime.proven_direct_access_after_restore";
    case StrictLifetimeRuleId::may_invalid_cfg_access_after_restore:
        return "lowir.stack_lifetime.may_invalid_cfg_access_after_restore";
    case StrictLifetimeRuleId::unsupported_indirect_jump:
        return "lowir.stack_lifetime.unsupported_indirect_jump";
    case StrictLifetimeRuleId::unsupported_malformed_block_chain:
        return "lowir.stack_lifetime.unsupported_malformed_block_chain";
    case StrictLifetimeRuleId::unsupported_untracked_restore:
        return "lowir.stack_lifetime.unsupported_untracked_restore";
    case StrictLifetimeRuleId::unsupported_unknown_or_derived_address:
        return "lowir.stack_lifetime.unsupported_unknown_or_derived_address";
    case StrictLifetimeRuleId::unsupported_analysis_incomplete:
        return "lowir.stack_lifetime.unsupported_analysis_incomplete";
    }
    return "lowir.stack_lifetime.unsupported_analysis_incomplete";
}

NativeStrictLifetimeFunctionReport evaluate_native_strict_lifetime_policy(
    const LowirFunctionFacts& facts)
{
    NativeStrictLifetimeFunctionReport report;
    report.symbol = facts.symbol;
    report.signature = facts.signature;
    report.name = facts.name;
    report.object_name = facts.object_name;
    report.source_file = facts.source_file;
    report.location = facts.location;

    append_epoch_accesses(report, facts.stack_epochs, facts.symbol, facts.name,
                          facts.source_file);

    for (const auto& obs : facts.stack_lifetime.observations) {
        const std::string& resolved_file =
            pick_source_file(obs.source_file, facts.source_file);
        if (!has_complete_access_ids(obs.instruction, obs.address_temp,
                                     obs.allocation, obs.restore, obs.block)) {
            StrictLifetimeFinding finding = make_finding(
                StrictLifetimeFindingKind::unsupported,
                StrictLifetimeRuleId::unsupported_analysis_incomplete,
                facts.symbol, facts.name, obs.location, resolved_file,
                "CFG stack lifetime observation is missing required IR identifiers");
            finding.block = obs.block;
            finding.instruction = obs.instruction;
            finding.address_temp = obs.address_temp;
            finding.allocation = obs.allocation;
            finding.restore = obs.restore;
            finding.access = map_cfg_access(obs.access);
            append_finding(report, std::move(finding));
            continue;
        }

        if (StrictLifetimeFinding* proven =
                find_matching_proven_epoch(report.findings, obs)) {
            proven->cfg_corroborated = true;
            if (proven->source_file.empty() && !obs.source_file.empty()) {
                proven->source_file = obs.source_file;
            }
            continue;
        }

        StrictLifetimeFinding finding = make_finding(
            StrictLifetimeFindingKind::advisory,
            StrictLifetimeRuleId::may_invalid_cfg_access_after_restore,
            facts.symbol, facts.name, obs.location, resolved_file,
            "Some CFG path reaches direct stack allocation access after stack "
            "restore; intra-block straight-line proof is absent");
        finding.block = obs.block;
        finding.instruction = obs.instruction;
        finding.address_temp = obs.address_temp;
        finding.allocation = obs.allocation;
        finding.restore = obs.restore;
        finding.access = map_cfg_access(obs.access);
        finding.exact_epoch_known = false;
        finding.cfg_corroborated = true;
        append_finding(report, std::move(finding));
    }

    for (const auto& unsup : facts.stack_lifetime.unsupported) {
        const StrictLifetimeRuleId rule = map_unsupported_rule(unsup.kind);
        StrictLifetimeFinding finding = make_finding(
            StrictLifetimeFindingKind::unsupported, rule, facts.symbol,
            facts.name, unsup.location, facts.source_file,
            unsupported_detail_text(unsup.kind));
        finding.block = unsup.block;
        finding.instruction = unsup.instruction;
        append_finding(report, std::move(finding));
    }

    check_stage_completeness(report, facts);
    finalize_function_status(report);
    return report;
}

NativeStrictLifetimePolicyResult evaluate_native_strict_lifetime_policy(
    const LowirFacts& facts)
{
    NativeStrictLifetimePolicyResult result;
    result.requested = facts.requested;
    result.facts_complete = facts.ok && facts.complete;
    result.status = result.facts_complete ? StrictLifetimeStatus::safe_verified
                                          : StrictLifetimeStatus::unsupported;
    result.functions.reserve(facts.functions.size());

    for (const auto& fn_facts : facts.functions) {
        NativeStrictLifetimeFunctionReport fn_report =
            evaluate_native_strict_lifetime_policy(fn_facts);
        result.proven_violation_count += fn_report.proven_violation_count;
        result.advisory_count += fn_report.advisory_count;
        result.unsupported_count += fn_report.unsupported_count;
        // Program metadata cannot override an incomplete owning policy stage.
        if (fn_report.unsupported_count != 0) result.facts_complete = false;
        result.status = combine_status(result.status, fn_report.status);
        result.functions.push_back(std::move(fn_report));
    }

    if (!result.facts_complete &&
        result.status == StrictLifetimeStatus::safe_verified) {
        result.status = StrictLifetimeStatus::unsupported;
    }
    result.lifetime_guarantee =
        result.facts_complete &&
        result.status == StrictLifetimeStatus::safe_verified;
    return result;
}

void detail::complete_standalone_stack_epoch_policy(
    NativeStrictLifetimeFunctionReport& report,
    const std::vector<LowirStackEpochAccess>& epochs,
    lowir::SymbolId symbol,
    const std::string& function_name,
    const std::string& source_file,
    lowir::DebugLocation location)
{
    append_epoch_accesses(report, epochs, symbol, function_name, source_file);

    append_finding(
        report,
        make_finding(
            StrictLifetimeFindingKind::unsupported,
            StrictLifetimeRuleId::unsupported_analysis_incomplete, symbol,
            function_name, std::move(location), source_file,
            "Straight-line stack epoch check does not cover CFG paths or derived "
            "addresses; full CFG and pointer-origin facts are required for a "
            "lifetime guarantee"));

    finalize_function_status(report);
}

}} // namespace cxc::gpu_compile

#include "gpu_compile/native_strict_lifetime_policy.hpp"

#include <cassert>
#include <string>

namespace {

using namespace cxc::gpu_compile;

FactStage make_computed_stage()
{
    FactStage stage;
    stage.state = FactState::computed;
    stage.requested = Device::cpu;
    stage.used = Device::cpu;
    stage.attempted = true;
    stage.completed = true;
    stage.fallback = false;
    return stage;
}

LowirFunctionFacts make_base_function_facts(lowir::SymbolId symbol,
                                            const char* name,
                                            const char* source_file)
{
    LowirFunctionFacts facts{};
    facts.symbol = symbol;
    facts.signature = lowir::SignatureId{1};
    facts.name = name;
    facts.object_name = name;
    facts.source_file = source_file;
    facts.stack_lifetime_stage = make_computed_stage();
    facts.pointer_origin_stage = make_computed_stage();
    return facts;
}

void test_proven_intra_block_epoch_violation()
{
    LowirFunctionFacts facts =
        make_base_function_facts(lowir::SymbolId{10}, "fn_proven", "kernel.cx");

    LowirStackEpochAccess epoch{
        lowir::InstId{42},
        lowir::TempId{7},
        lowir::InstId{11},
        lowir::InstId{30},
        lowir::BlockId{2},
        lowir::DebugLocation{},
        StackAccessKind::store};
    facts.stack_epochs.push_back(epoch);

    const NativeStrictLifetimeFunctionReport report =
        evaluate_native_strict_lifetime_policy(facts);

    assert(report.status == StrictLifetimeStatus::proven_violation);
    assert(!report.lifetime_guarantee);
    assert(report.proven_violation_count == 1);
    assert(report.advisory_count == 0);
    assert(report.unsupported_count == 0);
    assert(report.findings.size() == 1);

    const StrictLifetimeFinding& f = report.findings[0];
    assert(f.kind == StrictLifetimeFindingKind::proven_violation);
    assert(f.rule == StrictLifetimeRuleId::proven_direct_access_after_restore);
    assert(f.rule_code ==
           "lowir.stack_lifetime.proven_direct_access_after_restore");
    assert(f.function_symbol == lowir::SymbolId{10});
    assert(f.function_name == "fn_proven");
    assert(f.block == lowir::BlockId{2});
    assert(f.instruction == lowir::InstId{42});
    assert(f.address_temp == lowir::TempId{7});
    assert(f.allocation == lowir::InstId{11});
    assert(f.restore == lowir::InstId{30});
    assert(f.access == StrictLifetimeAccessKind::store);
    assert(f.source_file == "kernel.cx");
    assert(f.exact_epoch_known);
    assert(!f.cfg_corroborated);
}

void test_cfg_corroboration_deduplicates_proven_epoch()
{
    LowirFunctionFacts facts =
        make_base_function_facts(lowir::SymbolId{11}, "fn_corroborated", "");

    LowirStackEpochAccess epoch{
        lowir::InstId{50},
        lowir::TempId{8},
        lowir::InstId{12},
        lowir::InstId{31},
        lowir::BlockId{3},
        lowir::DebugLocation{},
        StackAccessKind::load};
    facts.stack_epochs.push_back(epoch);

    LowirStackLifetimeObservation obs;
    obs.instruction = lowir::InstId{50};
    obs.address_temp = lowir::TempId{8};
    obs.allocation = lowir::InstId{12};
    obs.restore = lowir::InstId{31};
    obs.block = lowir::BlockId{3};
    obs.access = StackLifetimeAccessKind::load;
    obs.source_file = "header.cxh";
    facts.stack_lifetime.observations.push_back(obs);

    const NativeStrictLifetimeFunctionReport report =
        evaluate_native_strict_lifetime_policy(facts);

    assert(report.status == StrictLifetimeStatus::proven_violation);
    assert(!report.lifetime_guarantee);
    assert(report.proven_violation_count == 1);
    assert(report.advisory_count == 0);
    assert(report.unsupported_count == 0);
    assert(report.findings.size() == 1);
    assert(report.findings[0].exact_epoch_known);
    assert(report.findings[0].cfg_corroborated);
    assert(report.findings[0].source_file == "header.cxh");
}

void test_cfg_only_observation_is_advisory_no_false_guarantee()
{
    LowirFunctionFacts facts =
        make_base_function_facts(lowir::SymbolId{12}, "fn_cfg_only", "cfg.cx");

    LowirStackLifetimeObservation obs;
    obs.instruction = lowir::InstId{60};
    obs.address_temp = lowir::TempId{9};
    obs.allocation = lowir::InstId{15};
    obs.restore = lowir::InstId{40};
    obs.block = lowir::BlockId{5};
    obs.access = StackLifetimeAccessKind::load;
    obs.source_file = "cfg.cx";
    facts.stack_lifetime.observations.push_back(obs);

    const NativeStrictLifetimeFunctionReport report =
        evaluate_native_strict_lifetime_policy(facts);

    assert(report.status == StrictLifetimeStatus::advisory_only);
    assert(!report.lifetime_guarantee);
    assert(report.proven_violation_count == 0);
    assert(report.advisory_count == 1);
    assert(report.unsupported_count == 0);
    assert(report.findings.size() == 1);
    assert(report.findings[0].kind == StrictLifetimeFindingKind::advisory);
    assert(report.findings[0].rule ==
           StrictLifetimeRuleId::may_invalid_cfg_access_after_restore);
    assert(report.findings[0].rule_code ==
           "lowir.stack_lifetime.may_invalid_cfg_access_after_restore");
    assert(!report.findings[0].exact_epoch_known);
    assert(report.findings[0].cfg_corroborated);
}

void test_unsupported_constructs_and_incomplete_stages()
{
    LowirFunctionFacts facts =
        make_base_function_facts(lowir::SymbolId{13}, "fn_unsup", "unsup.cx");

    const StackLifetimeUnsupportedKind kinds[] = {
        StackLifetimeUnsupportedKind::indirect_jump,
        StackLifetimeUnsupportedKind::malformed_block_chain,
        StackLifetimeUnsupportedKind::untracked_restore,
        StackLifetimeUnsupportedKind::unknown_or_derived_address};
    for (std::size_t i = 0; i < 4; ++i) {
        LowirStackLifetimeUnsupported item;
        item.instruction = lowir::InstId{100 + static_cast<unsigned>(i)};
        item.block = lowir::BlockId{7};
        item.kind = kinds[i];
        facts.stack_lifetime.unsupported.push_back(item);
    }

    const NativeStrictLifetimeFunctionReport report =
        evaluate_native_strict_lifetime_policy(facts);

    assert(report.status == StrictLifetimeStatus::unsupported);
    assert(!report.lifetime_guarantee);
    assert(report.proven_violation_count == 0);
    assert(report.advisory_count == 0);
    assert(report.unsupported_count == 4);
    assert(report.findings[0].rule ==
           StrictLifetimeRuleId::unsupported_indirect_jump);
    assert(report.findings[1].rule ==
           StrictLifetimeRuleId::unsupported_malformed_block_chain);
    assert(report.findings[2].rule ==
           StrictLifetimeRuleId::unsupported_untracked_restore);
    assert(report.findings[3].rule ==
           StrictLifetimeRuleId::unsupported_unknown_or_derived_address);

    LowirFunctionFacts fallback_facts =
        make_base_function_facts(lowir::SymbolId{14}, "fn_fallback", "fb.cx");
    fallback_facts.stack_lifetime_stage.fallback = true;
    fallback_facts.stack_lifetime_stage.message = "round budget exceeded";
    const NativeStrictLifetimeFunctionReport fb_report =
        evaluate_native_strict_lifetime_policy(fallback_facts);

    assert(fb_report.status == StrictLifetimeStatus::unsupported);
    assert(!fb_report.lifetime_guarantee);
    assert(fb_report.unsupported_count == 1);
    assert(fb_report.findings[0].rule ==
           StrictLifetimeRuleId::unsupported_analysis_incomplete);
}

void test_clean_verified_and_program_aggregation()
{
    LowirFacts program_facts{};
    program_facts.ok = true;
    program_facts.complete = true;
    program_facts.requested = Device::cpu;

    LowirFunctionFacts clean_fn =
        make_base_function_facts(lowir::SymbolId{20}, "fn_clean", "clean.cx");
    clean_fn.stack_lifetime_stage.state = FactState::empty;
    program_facts.functions.push_back(clean_fn);

    const NativeStrictLifetimePolicyResult clean_result =
        evaluate_native_strict_lifetime_policy(program_facts);
    assert(clean_result.facts_complete);
    assert(clean_result.status == StrictLifetimeStatus::safe_verified);
    assert(clean_result.lifetime_guarantee);
    assert(clean_result.proven_violation_count == 0);
    assert(clean_result.advisory_count == 0);
    assert(clean_result.unsupported_count == 0);

    program_facts.complete = false;
    const NativeStrictLifetimePolicyResult incomplete_result =
        evaluate_native_strict_lifetime_policy(program_facts);
    assert(!incomplete_result.facts_complete);
    assert(incomplete_result.status == StrictLifetimeStatus::unsupported);
    assert(!incomplete_result.lifetime_guarantee);

    program_facts.complete = true;
    LowirFunctionFacts adv_fn =
        make_base_function_facts(lowir::SymbolId{21}, "fn_adv", "adv.cx");
    LowirStackLifetimeObservation obs;
    obs.instruction = lowir::InstId{70};
    obs.address_temp = lowir::TempId{3};
    obs.allocation = lowir::InstId{4};
    obs.restore = lowir::InstId{5};
    obs.block = lowir::BlockId{1};
    adv_fn.stack_lifetime.observations.push_back(obs);
    program_facts.functions.push_back(adv_fn);

    const NativeStrictLifetimePolicyResult adv_result =
        evaluate_native_strict_lifetime_policy(program_facts);
    assert(adv_result.status == StrictLifetimeStatus::advisory_only);
    assert(!adv_result.lifetime_guarantee);
    assert(adv_result.advisory_count == 1);
}

void test_actual_empty_stage_and_inconsistent_coverage()
{
    LowirFacts facts{};
    facts.ok = facts.complete = true;
    auto fn = make_base_function_facts(lowir::SymbolId{30}, "empty", "empty.cx");
    // The real LowIR producer uses completed(false) for no-work, e.g. a
    // function without temporaries has an empty pointer-origin stage.
    fn.pointer_origin_stage.state = FactState::empty;
    fn.pointer_origin_stage.attempted = false;
    fn.pointer_origin_stage.completed = false;
    facts.functions = {fn};
    auto result = evaluate_native_strict_lifetime_policy(facts);
    assert(result.facts_complete && result.lifetime_guarantee);
    // Computed without an attempted analysis is not trusted.
    facts.functions[0].stack_lifetime_stage.attempted = false;
    result = evaluate_native_strict_lifetime_policy(facts);
    assert(!result.facts_complete && !result.lifetime_guarantee);
    assert(result.status == StrictLifetimeStatus::unsupported);
    facts.functions[0] = fn;
    facts.functions[0].stack_lifetime_stage.state = FactState::empty;
    LowirStackLifetimeObservation observation;
    observation.instruction = lowir::InstId{4};
    observation.block = lowir::BlockId{1};
    observation.address_temp = lowir::TempId{2};
    observation.allocation = lowir::InstId{1};
    observation.restore = lowir::InstId{3};
    facts.functions[0].stack_lifetime.observations.push_back(observation);
    result = evaluate_native_strict_lifetime_policy(facts);
    assert(!result.facts_complete && !result.lifetime_guarantee);
    assert(result.status == StrictLifetimeStatus::unsupported);
    facts.functions[0] = fn;
    facts.functions[0].pointer_origin_stage.message = "unavailable";
    result = evaluate_native_strict_lifetime_policy(facts);
    assert(!result.facts_complete && !result.lifetime_guarantee);
}

} // namespace

int main()
{
    test_proven_intra_block_epoch_violation();
    test_cfg_corroboration_deduplicates_proven_epoch();
    test_cfg_only_observation_is_advisory_no_false_guarantee();
    test_unsupported_constructs_and_incomplete_stages();
    test_clean_verified_and_program_aggregation();
    test_actual_empty_stage_and_inconsistent_coverage();
    return 0;
}

#include "../src/gpu_compile/lowir_call_effect_coverage.hpp"
#include <cassert>

using namespace cxc::gpu_compile;

int main() {
    // Small synthetic analysis facts using the same IDs as the LowIR stream.
    LowirInterproceduralEffects effects;
    LowirInterproceduralFunctionEffects callee;
    callee.symbol = 2;
    callee.local_summary_available = true;
    callee.intrinsic.local_reads = true;
    callee.intrinsic.local_writes = true;
    callee.propagated.local_reads = true;
    callee.propagated.local_writes = true;
    callee.propagated.nonlocal_reads = true;
    callee.body_coverage_complete = false;
    callee.all_nonlocal_boundaries_present = false;
    effects.functions.push_back(callee);

    LowirEffectCallCoverage direct;
    direct.caller = 1;
    direct.callee = 2;
    direct.instruction = 4;
    direct.target_kind = LowirCallTargetKind::defined_function;
    direct.uses_local_summary = true;
    effects.calls.push_back(direct);

    LowirEffectCallCoverage external;
    external.caller = 1;
    external.callee = 3;
    external.instruction = 5;
    external.target_kind = LowirCallTargetKind::external_function;
    external.boundary_present = true;
    external.may_read = false;
    external.may_write = true;
    external.may_unwind = false;
    effects.calls.push_back(external);

    LowirEffectCallCoverage indirect;
    indirect.caller = 1;
    indirect.instruction = 6;
    effects.calls.push_back(indirect);
    LowirEffectCallCoverage unresolved = indirect;
    unresolved.instruction = 7;
    unresolved.target_kind = LowirCallTargetKind::unresolved;
    effects.calls.push_back(unresolved);

    const auto projected = project_lowir_call_effect_coverage(effects);
    assert(projected.calls.size() == 4);
    const auto* d = projected.find(1, 4);
    assert(d && d->uses_propagated_effects);
    assert(d->may_read && d->may_write && d->may_unwind);
    assert(!d->body_coverage_complete);
    assert(!d->all_nonlocal_boundaries_present);
    const auto* e = projected.find(1, 5);
    assert(e && !e->uses_propagated_effects);
    assert(!e->may_read && e->may_write && !e->may_unwind);
    assert(e->coverage.target_kind == LowirCallTargetKind::external_function);
    const auto* i = projected.find(1, 6);
    const auto* u = projected.find(1, 7);
    assert(i && i->may_read && i->may_write && i->may_unwind);
    assert(u && u->may_read && u->may_write && u->may_unwind);
    assert(!projected.find(2, 4));

    effects.functions[0].body_coverage_complete = true;
    effects.functions[0].all_nonlocal_boundaries_present = true;
    const auto complete = project_lowir_call_effect_coverage(effects);
    const auto* complete_call = complete.find(1,4);
    assert(complete_call && complete_call->may_read && !complete_call->may_write && !complete_call->may_unwind);

    effects.functions[0].propagated.explicit_resume = true;
    auto resumed = project_lowir_call_effect_coverage(effects);
    assert(resumed.find(1, 4)->may_unwind);

    effects.functions[0].local_summary_available = false;
    auto missing = project_lowir_call_effect_coverage(effects);
    assert(!missing.find(1, 4)->uses_propagated_effects);
    assert(missing.find(1, 4)->may_write);

    effects.functions[0].local_summary_available = true;
    effects.functions.push_back(effects.functions[0]);
    effects.calls.push_back(direct);
    auto ambiguous = project_lowir_call_effect_coverage(effects);
    assert(!ambiguous.find(1, 4));
    assert(!ambiguous.calls[0].uses_propagated_effects);
    return 0;
}

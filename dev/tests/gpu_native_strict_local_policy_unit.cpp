#include "gpu_compile/native_strict_local_policy.hpp"
#include <cassert>

using namespace cxc::gpu_compile;

namespace {

FactStage computed_stage() {
    FactStage stage;
    stage.state = FactState::computed;
    stage.attempted = true;
    stage.completed = true;
    return stage;
}

void test_empty_and_incomplete() {
    LowirFacts facts;
    auto result = evaluate_native_strict_local(facts);
    assert(!result.has_diagnostics());
    assert(!result.full_strict);
    assert(!result.unsupported.empty());
    facts.ok = false;
    result = evaluate_native_strict_local(facts);
    bool found = false;
    for (const auto& item : result.unsupported) found |= item.area == "analysis";
    assert(found);
}

void test_observation_filtering() {
    LowirFacts facts;
    LowirFunctionFacts fn;
    fn.name = "local";
    fn.source_file = "local.cx";
    fn.pointer_origin_stage = computed_stage();
    fn.index_range_stage = computed_stage();

    LowirPointerDereference access;
    access.instruction = 1;
    access.kind = PointerDereferenceKind::nullable;
    fn.pointer_dereferences.push_back(access);
    access.instruction = 2;
    access.kind = PointerDereferenceKind::explicit_null;
    access.source_file = "included.cx";
    fn.pointer_dereferences.push_back(access);

    LowirIndexRange index;
    index.instruction = 3;
    index.slot = 0;
    index.status = IndexRangeStatus::may_outside;
    fn.index_ranges.push_back(index);
    index.instruction = 4;
    index.status = IndexRangeStatus::unknown;
    fn.index_ranges.push_back(index);
    index.instruction = 5;
    index.status = IndexRangeStatus::within_or_one_past;
    fn.index_ranges.push_back(index);
    index.instruction = 6;
    index.status = IndexRangeStatus::outside;
    fn.index_ranges.push_back(index);
    facts.functions.push_back(fn);

    const auto result = evaluate_native_strict_local(facts);
    assert(result.diagnostics.size() == 2);
    assert(result.diagnostics[0].code == "CXN1001");
    assert(result.diagnostics[0].instruction == 2);
    assert(result.diagnostics[0].source_file == "included.cx");
    assert(result.diagnostics[1].code == "CXN1002");
    assert(result.diagnostics[1].instruction == 6);
    assert(result.diagnostics[1].source_file == "local.cx");
    assert(!result.diagnostics[0].reason.empty());
    assert(!result.full_strict);
}

void test_unavailable_stages_and_missing_ids() {
    LowirFacts facts;
    LowirFunctionFacts fn;
    LowirPointerDereference access;
    access.kind = PointerDereferenceKind::explicit_null;
    access.instruction = 1;
    fn.pointer_dereferences.push_back(access);
    LowirIndexRange index;
    index.status = IndexRangeStatus::outside;
    index.instruction = 2;
    index.slot = 0;
    fn.index_ranges.push_back(index);
    facts.functions.push_back(fn);
    assert(evaluate_native_strict_local(facts).diagnostics.empty());

    auto& stored = facts.functions[0];
    stored.pointer_origin_stage = computed_stage();
    stored.index_range_stage = computed_stage();
    stored.pointer_dereferences[0].instruction = lowir::kNoId;
    stored.index_ranges[0].slot = lowir::kNoId;
    assert(evaluate_native_strict_local(facts).diagnostics.empty());
    stored.index_ranges[0].slot = 0;
    stored.index_range_stage.completed = false;
    assert(evaluate_native_strict_local(facts).diagnostics.empty());
}

} // namespace

int main() {
    test_empty_and_incomplete();
    test_observation_filtering();
    test_unavailable_stages_and_missing_ids();
}

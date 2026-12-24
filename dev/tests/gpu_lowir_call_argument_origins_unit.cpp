#include "gpu_compile/lowir_call_argument_origins.hpp"

#include <cassert>

using namespace cxc::gpu_compile;

// Source-only fixture entry points. The parent test runner may invoke these
// from its normal unit-test entry point.
void gpu_lowir_call_argument_origins_empty_program_unit()
{
    lowir::Program program;
    const auto result = analyze_lowir_call_argument_origins(program, {});
    assert(result.arguments.empty());
    assert(result.issues.empty());
}

void gpu_lowir_call_argument_origins_unused_facts_unit()
{
    lowir::Program program;
    LowirFunctionPointerOrigins facts;
    facts.function = 17;
    LowirPointerOriginRow row;
    row.temp = 3;
    row.unknown = true;
    row.origins.push_back({PointerOriginKind::slot, 2});
    facts.facts.rows.push_back(row);
    const auto result = analyze_lowir_call_argument_origins(program, {facts});
    assert(result.arguments.empty());
    assert(result.issues.empty());
    assert(facts.facts.rows.front().origins.front().id == 2);
}

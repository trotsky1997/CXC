#include "gpu_compile/lowir_unwind_call_summary.hpp"

#include <cassert>

using namespace cxc::gpu_compile;

namespace {

void test_unwind_call_projection() {
    LowirCallGraph graph;
    LowirCallEdge first;
    first.caller = 1;
    first.callee = 2;
    first.instruction = 7;
    first.target_kind = LowirCallTargetKind::defined_function;
    graph.edges.push_back(first);
    auto second = first;
    second.caller = 3;
    graph.edges.push_back(second);
    auto external = first;
    external.callee = 4;
    external.instruction = 8;
    external.target_kind = LowirCallTargetKind::external_function;
    graph.edges.push_back(external);
    auto unresolved = external;
    unresolved.callee = lowir::kNoId;
    unresolved.instruction = 9;
    unresolved.target_kind = LowirCallTargetKind::unresolved;
    graph.edges.push_back(unresolved);
    auto indirect = unresolved;
    indirect.target_kind = LowirCallTargetKind::indirect;
    graph.edges.push_back(indirect);

    LowirInterproceduralEffects effects;
    LowirEffectCallCoverage coverage;
    coverage.caller = first.caller;
    coverage.callee = first.callee;
    coverage.instruction = first.instruction;
    coverage.target_kind = first.target_kind;
    coverage.may_unwind = false;
    effects.calls.push_back(coverage);

    LowirLocalUnwindFacts local;
    local.caller = 1;
    NativeExceptionPath path{};
    path.edge.origin = 7;
    path.edge.handler_marker = 20;
    path.reachable_blocks.push_back(30);
    local.flow.paths.push_back(path);
    auto unrelated = path;
    unrelated.edge.origin = 8;
    local.flow.paths.push_back(unrelated);
    CleanupExitObservation cleanup;
    cleanup.origin = 7;
    cleanup.handler = 20;
    cleanup.exit = 31;
    cleanup.kind = CleanupExitKind::resume_exception;
    local.exits.rows.push_back(cleanup);
    auto other_exit = cleanup;
    other_exit.handler = 21;
    local.exits.rows.push_back(other_exit);
    local.exits.truncated = true;

    std::vector<LowirUnwindDeclaration> declarations = {
        {2, LowirUnwindBoundary::noexcept_boundary},
        {4, LowirUnwindBoundary::may_unwind}
    };
    const auto summary = summarize_lowir_unwind_calls(
        graph, effects, declarations, {local});
    assert(summary.calls.size() == 4);
    const auto& a = summary.calls[0];
    assert(a.edge.caller == 1 && a.edge.callee == 2 && a.edge.instruction == 7);
    assert(a.boundary == LowirUnwindBoundary::noexcept_boundary);
    assert(a.has_effect_coverage && !a.effects.may_unwind);
    assert(a.has_local_facts && a.local_exits_truncated);
    assert(a.handlers.size() == 1 && a.handlers[0].exits.size() == 1);
    assert(a.handlers[0].exits[0].kind == CleanupExitKind::resume_exception);
    assert(a.handlers[0].path.reachable_blocks[0] == 30);
    assert(summary.calls[1].edge.caller == 3);
    assert(!summary.calls[1].has_local_facts && !summary.calls[1].has_effect_coverage);
    assert(summary.calls[2].boundary == LowirUnwindBoundary::may_unwind);
    assert(summary.calls[2].handlers.size() == 1);
    assert(summary.calls[3].boundary == LowirUnwindBoundary::unknown);
}

void test_unknown_and_conflicting_declarations() {
    LowirCallGraph graph;
    LowirCallEdge edge;
    edge.caller = 1;
    edge.callee = 2;
    edge.instruction = 3;
    edge.target_kind = LowirCallTargetKind::external_function;
    graph.edges.push_back(edge);
    LowirInterproceduralEffects effects;
    auto unknown = summarize_lowir_unwind_calls(graph, effects, {}, {});
    assert(unknown.calls[0].boundary == LowirUnwindBoundary::unknown);
    assert(!unknown.calls[0].conflicting_declarations);
    assert(!unknown.calls[0].has_local_facts);
    auto conflict = summarize_lowir_unwind_calls(graph, effects, {
        {2, LowirUnwindBoundary::may_unwind},
        {2, LowirUnwindBoundary::noexcept_boundary}
    }, {});
    assert(conflict.calls[0].conflicting_declarations);
    assert(conflict.calls[0].boundary == LowirUnwindBoundary::unknown);
}

} // namespace

int main() {
    test_unwind_call_projection();
    test_unknown_and_conflicting_declarations();
}

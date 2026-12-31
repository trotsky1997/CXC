#include "gpu_compile/lowir_direct_return_alias.hpp"
#ifndef CXC_NATIVE_DIRECT_RETURN_PROJECTION_ONLY
#include "lowir/text_reader.h"
#endif

#include <cassert>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

LowirCallEdge defined_edge(lowir::SymbolId caller, lowir::SymbolId callee,
                           lowir::InstId instruction) {
    LowirCallEdge edge;
    edge.caller = caller;
    edge.callee = callee;
    edge.instruction = instruction;
    edge.target_kind = LowirCallTargetKind::defined_function;
    return edge;
}

LowirCallArgumentOrigin pointer_argument(lowir::SymbolId caller, lowir::SymbolId callee,
                                         lowir::InstId instruction, std::uint32_t ordinal) {
    LowirCallArgumentOrigin argument;
    argument.caller = caller;
    argument.callee = callee;
    argument.instruction = instruction;
    argument.ordinal = ordinal;
    argument.target_kind = LowirCallTargetKind::defined_function;
    argument.kind = CallArgumentOriginKind::pointer_temp;
    argument.unknown = false;
    return argument;
}

void projects_explicit_returns_and_keeps_unknown() {
    LowirCallGraph graph;
    graph.functions = {1, 2};
    graph.edges.push_back(defined_edge(1, 2, 10));
    LowirCallArgumentOrigins arguments;
    auto argument = pointer_argument(1, 2, 10, 1);
    argument.origins.push_back(PointerOrigin{});
    argument.unknown = true;
    arguments.arguments.push_back(argument);
    LowirFunctionReturnPointerOrigins summary;
    summary.function = 2;
    LowirReturnPointerObservation observation;
    observation.instruction = 20;
    observation.evidence = {
        {ReturnPointerOriginKind::parameter_temp, 1},
        {ReturnPointerOriginKind::global_symbol, 7},
        {ReturnPointerOriginKind::local_slot, 8},
        {ReturnPointerOriginKind::null_pointer, lowir::kNoId},
        {ReturnPointerOriginKind::unknown, lowir::kNoId}
    };
    summary.returns.push_back(observation);
    const auto result = project_lowir_direct_return_aliases(graph, arguments, {summary});
    assert(result.size() == 1);
    const auto& e = result[0].evidence;
    assert(e.size() == 6);
    assert(e[0].kind == DirectReturnAliasKind::caller_origin);
    assert(e[0].parameter == 1 && e[0].return_instruction == 20);
    assert(e[1].kind == DirectReturnAliasKind::unknown && e[1].parameter == 1);
    assert(e[2].kind == DirectReturnAliasKind::global_symbol && e[2].id == 7);
    assert(e[3].kind == DirectReturnAliasKind::callee_local_slot && e[3].id == 8);
    assert(e[4].kind == DirectReturnAliasKind::null_pointer);
    assert(e[5].kind == DirectReturnAliasKind::unknown);
}

void assert_default_unknown(const std::vector<LowirDirectReturnAlias>& result) {
    assert(result.size() == 1 && result[0].evidence.size() == 1);
    const auto& call = result[0];
    assert(call.caller == 1 && call.callee == 2 && call.instruction == 10);
    const auto& e = call.evidence[0];
    assert(e.kind == DirectReturnAliasKind::unknown);
    assert(e.id == lowir::kNoId && e.return_instruction == lowir::kNoId && e.parameter == lowir::kNoId);
    assert(e.caller_origin.kind == PointerOriginKind::slot && e.caller_origin.id == lowir::kNoId);
}

void rejects_unresolved_and_ambiguous_evidence() {
    LowirCallGraph graph;
    graph.functions = {1, 2};
    graph.edges.push_back(defined_edge(1, 2, 10));
    graph.edges.push_back(defined_edge(1, 9, 11));
    auto external = defined_edge(1, 2, 12);
    external.target_kind = LowirCallTargetKind::external_function;
    graph.edges.push_back(external);
    external.target_kind = LowirCallTargetKind::indirect;
    graph.edges.push_back(external);
    external.target_kind = LowirCallTargetKind::unresolved;
    graph.edges.push_back(external);
    LowirFunctionReturnPointerOrigins summary;
    summary.function = 2;
    LowirReturnPointerObservation observation;
    observation.evidence.push_back({ReturnPointerOriginKind::parameter_temp, 0});
    summary.returns.push_back(observation);
    LowirCallArgumentOrigins arguments;
    auto argument = pointer_argument(1, 2, 10, 0);
    argument.origins.push_back(PointerOrigin{});
    arguments.arguments = {argument, argument};
    auto result = project_lowir_direct_return_aliases(graph, arguments, {summary});
    assert(result.size() == 1 && result[0].evidence.size() == 1);
    assert(result[0].evidence[0].kind == DirectReturnAliasKind::unknown);
    result = project_lowir_direct_return_aliases(graph, arguments, {summary, summary});
    assert(result[0].evidence[0].kind == DirectReturnAliasKind::unknown);
    assert_default_unknown(result);
    result = project_lowir_direct_return_aliases(graph, arguments, {});
    assert(result[0].evidence[0].kind == DirectReturnAliasKind::unknown);
    assert_default_unknown(result);
    LowirFunctionReturnPointerOrigins empty;
    empty.function = 2;
    result = project_lowir_direct_return_aliases(graph, arguments, {empty});
    assert_default_unknown(result);

}

void scopes_arguments_to_each_call() {
    LowirCallGraph graph;
    graph.functions = {1, 2, 3};
    graph.edges = {defined_edge(1, 2, 10), defined_edge(3, 2, 10)};
    LowirFunctionReturnPointerOrigins summary;
    summary.function = 2;
    LowirReturnPointerObservation observation;
    observation.evidence.push_back({ReturnPointerOriginKind::parameter_temp, 0});
    summary.returns.push_back(observation);
    LowirCallArgumentOrigins arguments;
    auto argument = pointer_argument(1, 2, 10, 0);
    argument.origins.push_back(PointerOrigin{});
    arguments.arguments.push_back(argument);
    auto result = project_lowir_direct_return_aliases(graph, arguments, {summary});
    assert(result.size() == 2);
    assert(result[0].evidence[0].kind == DirectReturnAliasKind::caller_origin);
    assert(result[1].evidence[0].kind == DirectReturnAliasKind::unknown);
    arguments.arguments[0].kind = CallArgumentOriginKind::unsupported;
    result = project_lowir_direct_return_aliases(graph, arguments, {summary});
    assert(result[0].evidence[0].kind == DirectReturnAliasKind::unknown);
}

#ifndef CXC_NATIVE_DIRECT_RETURN_PROJECTION_ONLY
void known_global_argument() {
    lowir::Program program;
    const char* source = R"ir(global @lock : i32 = 0
declare function @callback() -> void
function @identity(%p : ptr) -> ptr [unwind=no] {
  block ^entry:
    return ptr %p
}
function @caller() -> ptr {
  block ^entry:
    %g = call ptr @identity(@lock)
    %f = call ptr @identity(@callback)
    return ptr %g
}
)ir";
    std::string error;
    assert(lowir::read_program_text(program, source, "direct-global.lowir", error));
    const auto origins = analyze_lowir_call_argument_origins(program, {});
    assert(origins.arguments.size() == 2);
    const auto& known = origins.arguments.front();
    assert(known.kind == CallArgumentOriginKind::pointer_global && !known.unknown);
    assert(known.origins.size() == 1 && known.origins[0].kind == PointerOriginKind::global);
    assert(known.origins[0].id == known.argument.index);
    assert(origins.arguments.back().unknown);
    LowirFunctionReturnPointerOrigins summary;
    summary.function = known.callee;
    LowirReturnPointerObservation observation;
    observation.evidence.push_back({ReturnPointerOriginKind::parameter_temp, 0});
    summary.returns.push_back(observation);
    const auto returns = analyze_lowir_direct_return_aliases(program, origins, {summary});
    assert(returns.size() == 2 && returns[0].evidence[0].kind == DirectReturnAliasKind::caller_origin);
    assert(returns[0].evidence[0].caller_origin.id == known.argument.index);
    assert(returns[1].evidence[0].kind == DirectReturnAliasKind::unknown);
}
#endif

} // namespace

int main() {
    projects_explicit_returns_and_keeps_unknown();
    rejects_unresolved_and_ambiguous_evidence();
    scopes_arguments_to_each_call();
#ifndef CXC_NATIVE_DIRECT_RETURN_PROJECTION_ONLY
    known_global_argument();
#endif
    return 0;
}

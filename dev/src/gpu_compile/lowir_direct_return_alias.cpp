#include "gpu_compile/lowir_direct_return_alias.hpp"

#include <algorithm>

namespace cxc { namespace gpu_compile {
namespace {

// Duplicate rows cannot establish a unique source of evidence.
const LowirFunctionReturnPointerOrigins* find_returns(
    const std::vector<LowirFunctionReturnPointerOrigins>& returns,
    lowir::SymbolId function) {
    const LowirFunctionReturnPointerOrigins* found = nullptr;
    for (const auto& row : returns) {
        if (row.function != function) continue;
        if (found) return nullptr;
        found = &row;
    }
    return found;
}

const LowirCallArgumentOrigin* find_argument(
    const LowirCallArgumentOrigins& arguments, const LowirCallEdge& edge,
    std::uint32_t ordinal) {
    const LowirCallArgumentOrigin* found = nullptr;
    for (const auto& row : arguments.arguments) {
        if (row.caller != edge.caller || row.callee != edge.callee ||
            row.instruction != edge.instruction || row.ordinal != ordinal ||
            row.target_kind != LowirCallTargetKind::defined_function) continue;
        if (found) return nullptr;
        found = &row;
    }
    return found;
}

bool is_definition(const LowirCallGraph& graph, lowir::SymbolId id) {
    return id != lowir::kNoId &&
        std::find(graph.functions.begin(), graph.functions.end(), id) != graph.functions.end();
}

} // namespace

std::vector<LowirDirectReturnAlias> project_lowir_direct_return_aliases(
    const LowirCallGraph& graph,
    const LowirCallArgumentOrigins& arguments,
    const std::vector<LowirFunctionReturnPointerOrigins>& returns) {
    std::vector<LowirDirectReturnAlias> result;
    for (const auto& edge : graph.edges) {
        if (edge.target_kind != LowirCallTargetKind::defined_function ||
            !is_definition(graph, edge.caller) || !is_definition(graph, edge.callee)) continue;

        LowirDirectReturnAlias call;
        call.caller = edge.caller;
        call.callee = edge.callee;
        call.instruction = edge.instruction;
        const auto* summary = find_returns(returns, edge.callee);
        if (!summary || summary->returns.empty()) {
            call.evidence.push_back(LowirDirectReturnAliasEvidence{});
        } else {
            for (const auto& observation : summary->returns) {
                if (observation.evidence.empty()) {
                    LowirDirectReturnAliasEvidence unknown;
                    unknown.return_instruction = observation.instruction;
                    call.evidence.push_back(unknown);
                }
                for (const auto& origin : observation.evidence) {
                    LowirDirectReturnAliasEvidence evidence;
                    evidence.return_instruction = observation.instruction;
                    switch (origin.kind) {
                    case ReturnPointerOriginKind::parameter_temp: {
                        evidence.parameter = origin.id;
                        const auto* argument = origin.id == lowir::kNoId ? nullptr :
                            find_argument(arguments, edge, origin.id);
                        if (!argument || (argument->kind != CallArgumentOriginKind::pointer_temp &&
                                          argument->kind != CallArgumentOriginKind::pointer_global)) {
                            call.evidence.push_back(evidence);
                            break;
                        }
                        for (const auto& actual : argument->origins) {
                            auto projected = evidence;
                            projected.kind = DirectReturnAliasKind::caller_origin;
                            projected.caller_origin = actual;
                            call.evidence.push_back(projected);
                        }
                        if (argument->unknown || argument->origins.empty())
                            call.evidence.push_back(evidence);
                        break;
                    }
                    case ReturnPointerOriginKind::global_symbol:
                        if (origin.id != lowir::kNoId) {
                            evidence.kind = DirectReturnAliasKind::global_symbol;
                            evidence.id = origin.id;
                        }
                        call.evidence.push_back(evidence);
                        break;
                    case ReturnPointerOriginKind::local_slot:
                        if (origin.id != lowir::kNoId) {
                            evidence.kind = DirectReturnAliasKind::callee_local_slot;
                            evidence.id = origin.id;
                        }
                        call.evidence.push_back(evidence);
                        break;
                    case ReturnPointerOriginKind::null_pointer:
                        evidence.kind = DirectReturnAliasKind::null_pointer;
                        call.evidence.push_back(evidence);
                        break;
                    case ReturnPointerOriginKind::unknown:
                    default:
                        call.evidence.push_back(evidence);
                        break;
                    }
                }
            }
        }
        result.push_back(call);
    }
    return result;
}

std::vector<LowirDirectReturnAlias> analyze_lowir_direct_return_aliases(
    const lowir::Program& program,
    const LowirCallArgumentOrigins& arguments,
    const std::vector<LowirFunctionReturnPointerOrigins>& returns) {
    return project_lowir_direct_return_aliases(build_lowir_call_graph(program), arguments, returns);
}

} } // namespace cxc::gpu_compile

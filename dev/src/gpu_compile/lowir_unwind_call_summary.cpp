#include "lowir_unwind_call_summary.hpp"

#include <utility>

namespace cxc { namespace gpu_compile {

LowirUnwindCallSummary summarize_lowir_unwind_calls(
    const LowirCallGraph& graph,
    const LowirInterproceduralEffects& effects,
    const std::vector<LowirUnwindDeclaration>& declarations,
    const std::vector<LowirLocalUnwindFacts>& local_facts) {
    LowirUnwindCallSummary result;
    for (const auto& edge : graph.edges) {
        if (edge.target_kind == LowirCallTargetKind::indirect)
            continue;
        LowirUnwindCallSite site;
        site.edge = edge;
        bool declared = false;
        if (edge.callee != lowir::kNoId) {
            for (const auto& declaration : declarations) {
                if (declaration.callee != edge.callee)
                    continue;
                if (!declared) {
                    site.boundary = declaration.boundary;
                    declared = true;
                } else if (site.boundary != declaration.boundary) {
                    site.conflicting_declarations = true;
                }
            }
        }
        if (site.conflicting_declarations)
            site.boundary = LowirUnwindBoundary::unknown;

        for (const auto& coverage : effects.calls) {
            if (coverage.caller == edge.caller &&
                coverage.instruction == edge.instruction &&
                coverage.callee == edge.callee &&
                coverage.target_kind == edge.target_kind) {
                site.effects = coverage;
                site.has_effect_coverage = true;
                break;
            }
        }
        for (const auto& local : local_facts) {
            if (local.caller != edge.caller)
                continue;
            site.has_local_facts = true;
            site.local_exits_truncated = local.exits.truncated;
            site.local_issues = local.flow.issues;
            for (const auto& path : local.flow.paths) {
                if (path.edge.origin != edge.instruction)
                    continue;
                LowirUnwindHandlerProjection projection;
                projection.path = path;
                for (const auto& exit : local.exits.rows) {
                    if (exit.origin == edge.instruction &&
                        exit.handler == path.edge.handler_marker)
                        projection.exits.push_back(exit);
                }
                site.handlers.push_back(std::move(projection));
            }
            break;
        }
        result.calls.push_back(std::move(site));
    }
    return result;
}

}} // namespace cxc::gpu_compile

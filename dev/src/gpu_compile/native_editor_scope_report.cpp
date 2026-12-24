#include "native_editor_scope_report.hpp"
#include "native_scope_lookup_batch.hpp"
#include "lex/identifier_table.h"
#include <utility>
namespace cxc { namespace gpu_compile {
namespace {
const char* state_name(ScopeNameState state) {
    switch (state) {
    case ScopeNameState::missing: return "missing";
    case ScopeNameState::found: return "found";
    case ScopeNameState::ambiguous: return "ambiguous";
    case ScopeNameState::invalid_name: return "invalid-name";
    case ScopeNameState::invalid_scope: return "invalid-scope";
    case ScopeNameState::invalid_parent: return "invalid-parent";
    case ScopeNameState::cycle: return "cycle";
    case ScopeNameState::unsupported: return "unsupported";
    }
    return "unknown";
}
}
EditorScopeBatchReport describe_editor_scope_batch(const sema::SemanticGraph& graph,
    const std::vector<EditorScopeBatchPoint>& points, const std::string& requested) {
    EditorScopeBatchReport report; report.requested = requested;
    if (points.empty()) { report.status = "no-work"; report.used = "none"; return report; }
    auto index = NativeScopeLookupBatch::build(graph, [](const Identifier* id) noexcept {
        return id ? id->spelling : nullptr;
    });
    if (!index.error.empty()) { report.status = "failed"; report.error = index.error; return report; }
    std::vector<NativeScopeQuery> queries; queries.reserve(points.size());
    for (const auto& point : points) queries.push_back({point.scope, point.name});
    const bool gpu = requested == "gpu" || requested == "auto";
    auto result = index.value.lookup(queries, gpu ? NativeScopeBackend::gpu : NativeScopeBackend::cpu);
    report.used = gpu ? "gpu" : "cpu";
    if (!result.error.empty() && requested == "auto") {
        report.used = "cpu"; result = index.value.lookup(queries, NativeScopeBackend::cpu);
    }
    if (!result.error.empty()) { report.status = "failed"; report.error = result.error; return report; }
    report.status = "computed";
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& item = result.value[i];
        EditorScopeBatchRow row; row.point = points[i]; row.resolved_scope = item.scope_id;
        row.state = state_name(item.state); row.unsupported = item.unsupported; row.matches = item.match_count;
        report.rows.push_back(std::move(row));
    }
    return report;
}
} }

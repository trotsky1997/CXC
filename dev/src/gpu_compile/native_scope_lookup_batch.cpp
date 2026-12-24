#include "native_scope_lookup_batch.hpp"

#include <string>
#include <utility>

namespace cxc { namespace gpu_compile {

Outcome<NativeScopeLookupBatch> NativeScopeLookupBatch::build(
    const sema::SemanticGraph& graph, IdentifierSpelling spelling) {
    Outcome<NativeScopeLookupBatch> out;
    auto flattened = flatten_scope_columns(graph, spelling);
    if (!flattened.error.empty()) {
        out.error = flattened.error;
        return out;
    }
    auto& index = out.value;
    index.columns_ = std::move(flattened.value);
    for (std::size_t i = 0; i < index.columns_.scopes.size(); ++i) {
        const auto id = index.columns_.scopes[i].source_id;
        if (!index.dense_scopes_.emplace(id, static_cast<std::uint32_t>(i)).second) {
            out.error = "duplicate semantic scope ID";
            return out;
        }
    }
    for (std::size_t i = 0; i < index.columns_.names.size(); ++i)
        index.dense_names_.emplace(index.columns_.names[i], static_cast<std::uint32_t>(i));
    return out;
}

Outcome<std::vector<NativeScopeResult>> NativeScopeLookupBatch::lookup(
    const std::vector<NativeScopeQuery>& queries, NativeScopeBackend backend) const {
    Outcome<std::vector<NativeScopeResult>> out;
    if (backend != NativeScopeBackend::cpu && backend != NativeScopeBackend::gpu) {
        out.error = "invalid scope lookup backend";
        return out;
    }

    std::vector<LookupQuery> dense_queries;
    std::vector<std::size_t> positions;
    dense_queries.reserve(queries.size());
    positions.reserve(queries.size());
    out.value.resize(queries.size());
    bool needs_absent_name = false;
    for (std::size_t i = 0; i < queries.size(); ++i) {
        const auto& query = queries[i];
        auto& result = out.value[i];
        if (query.name.empty()) {
            result.state = ScopeNameState::invalid_name;
            continue;
        }
        const auto scope = dense_scopes_.find(query.scope_id);
        if (scope == dense_scopes_.end()) {
            result.state = ScopeNameState::invalid_scope;
            continue;
        }
        const auto name = dense_names_.find(std::string(query.name));
        // A spelling absent from the snapshot must still traverse the chain:
        // an unsupported scope can contain bindings omitted during flattening.
        const bool absent = name == dense_names_.end();
        needs_absent_name = needs_absent_name || absent;
        const auto name_id = absent ? static_cast<std::uint32_t>(columns_.names.size()) : name->second;
        dense_queries.push_back(LookupQuery{name_id, scope->second});
        positions.push_back(i);
    }
    if (dense_queries.empty()) return out;

    // The extra name has no rows and is never added to the persistent index.
    ScopeColumns extended;
    const ScopeColumns* active = &columns_;
    if (needs_absent_name) {
        if (columns_.names.size() >= lookup_root) {
            out.value.clear();
            out.error = "no dense name ID available for absent spelling";
            return out;
        }
        extended = columns_;
        extended.names.emplace_back();
        active = &extended;
    }
    // Each flattened binding has a unique spelling in its scope. A single slot
    // suffices for a unique result, and ambiguity is reported by match_count.
    auto batch = backend == NativeScopeBackend::cpu
        ? scope_name_queries_cpu(*active, dense_queries, 1)
        : scope_name_queries_gpu(*active, dense_queries, 1);
    if (!batch.error.empty()) {
        out.value.clear();
        out.error = batch.error;
        return out;
    }
    const auto fail = [&out]() {
        out.value.clear();
        out.error = "invalid scope lookup backend result";
    };
    if (batch.value.capacity != 1 || batch.value.results.size() != dense_queries.size() ||
        batch.value.symbols.size() != dense_queries.size()) {
        fail();
        return out;
    }
    for (std::size_t i = 0; i < dense_queries.size(); ++i) {
        const auto& dense = batch.value.results[i];
        auto& result = out.value[positions[i]];
        result.state = dense.state;
        result.unsupported = dense.unsupported;
        result.match_count = dense.match_count;
        if (dense.scope_id != lookup_root) {
            if (dense.scope_id >= columns_.scopes.size()) {
                fail();
                return out;
            }
            result.scope_id = columns_.scopes[dense.scope_id].source_id;
        }
        if (dense.state == ScopeNameState::found) {
            const auto symbol = batch.value.symbols[i];
            if (dense.match_count != 1 || dense.stored_count != 1 ||
                dense.scope_id == lookup_root || symbol >= columns_.binding_origins.size()) {
                fail();
                return out;
            }
            result.binding = columns_.binding_origins[symbol];
        }
    }
    return out;
}

} } // namespace cxc::gpu_compile

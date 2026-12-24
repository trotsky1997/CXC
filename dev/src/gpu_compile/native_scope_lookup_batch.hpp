#pragma once

#include "scope_name_queries.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class NativeScopeBackend { cpu, gpu };

struct NativeScopeQuery {
    std::uint32_t scope_id; // Semantic Scope::id, never a dense ID.
    std::string_view name;
};

struct NativeScopeResult {
    ScopeNameState state = ScopeNameState::missing;
    // The semantic scope where lookup stopped, if one was reported.
    std::uint32_t scope_id = lookup_root;
    std::uint32_t unsupported = 0;
    std::size_t match_count = 0;
    // Set only for a unique, supported match.
    const sema::Binding* binding = nullptr;

    bool needs_native_lookup() const noexcept {
        return state != ScopeNameState::found && state != ScopeNameState::missing;
    }
};

// Snapshot of the lexical subset of a semantic graph. The graph and its
// bindings must outlive use of the snapshot and remain unchanged during use.
// Query names are borrowed only for the duration of lookup().
class NativeScopeLookupBatch {
public:
    static Outcome<NativeScopeLookupBatch> build(const sema::SemanticGraph& graph,
                                                  IdentifierSpelling spelling);

    Outcome<std::vector<NativeScopeResult>> lookup(
        const std::vector<NativeScopeQuery>& queries,
        NativeScopeBackend backend = NativeScopeBackend::cpu) const;

    const ScopeColumns& columns() const noexcept { return columns_; }

private:
    ScopeColumns columns_;
    std::unordered_map<std::uint32_t, std::uint32_t> dense_scopes_;
    std::unordered_map<std::string, std::uint32_t> dense_names_;
};

// Caller integration
// Add native_scope_lookup_batch.cpp to the host compiler's gpu_compile sources
// alongside sema_scope_columns.cpp and the existing scope-name backend sources.
// Build once after semantic graph construction with the project's Identifier
// spelling accessor. Check build.error before using build.value. Submit each
// query with the actual Scope::id and its spelling. Check lookup.error before
// consuming results in input order. Use binding only for state == found.
// For needs_native_lookup(), invoke the existing semantic lookup with the
// original scope and name. A missing result applies only to this lexical walk.
// GPU selection requires the existing scope_name_queries_gpu implementation.
// Backend errors are returned to the caller without silently changing backend.
// Qualified lookup, ADL, overload resolution, and other contextual lookup must
// remain with the semantic implementation. Submit only plain lexical names.

} } // namespace cxc::gpu_compile

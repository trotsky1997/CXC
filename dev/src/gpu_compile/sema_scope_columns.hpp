#pragma once

#include "name_lookup.hpp"
#include "sema/semantic_unit.h"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Identifier is intentionally resolved by the caller: identifier.h is not
// part of this adapter's contract, and only a non-empty spelling is accepted.
using IdentifierSpelling = const char* (*)(const Identifier*) noexcept;

enum ScopeUnsupported : std::uint32_t {
    scope_supported = 0,
    scope_has_using_directives = 1u << 0,
    scope_has_class_bases = 1u << 1,
    scope_has_overloads = 1u << 2,
    scope_has_complex_binding = 1u << 3,
    scope_has_complex_scope = 1u << 4
};

struct ScopeColumn {
    std::uint32_t source_id;       // Semantic Scope::id, retained for diagnostics.
    std::uint32_t parent_id;       // Dense ID, or lookup_root for the graph root.
    std::uint32_t unsupported;     // ScopeUnsupported bit set.
};

struct ScopeColumns {
    std::vector<ScopeColumn> scopes;       // Deterministic depth-first child order.
    std::vector<std::uint32_t> parents;    // Directly usable by lookup_cpu/lookup_gpu.
    std::vector<SymbolRow> rows;           // Dense name, scope and binding IDs.
    std::vector<std::string> names;        // Owns every spelling; names[i] has ID i.
    std::vector<const sema::Binding*> binding_origins; // symbol_id -> source binding.
    std::vector<std::uint32_t> unsupported_scopes;    // Dense scope IDs with nonzero flags.
};

// Extract the subset representable by the bounded lexical lookup stage.
// Returns an error for malformed scope trees, duplicate scope IDs, or missing
// identifier spellings. Unsupported semantic constructs are recorded per scope
// and their bindings are omitted where this stage cannot model them.
Outcome<ScopeColumns> flatten_scope_columns(const sema::SemanticGraph& graph,
                                             IdentifierSpelling spelling);

} } // namespace cxc::gpu_compile

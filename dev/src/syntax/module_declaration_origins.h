// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "syntax/module_source_graph.h"
#include <map>

namespace syntax {
// AST provenance, not C++ module attachment or entity visibility. Source unit
// indices are local to this specific graph. Never propagate written export
// intent along import edges. Semantic binding remains a separate future step.
struct ModuleDeclarationOrigin {
    size_t source_unit;
    uint32_t export_location;
    WrittenExportForm written_export;
};

// Own the graph and its parser arenas so association pointers remain live.
// No mutable access to graph/nodes is exposed. Borrowed AST pointers and
// origins must not outlive this object or replacement with another graph.
class ModuleDeclarationOrigins {
public:
    // Consume a successfully inspected graph and index its explicit
    // namespace-level declaration ASTs. On malformed input, leave empty.
    bool assign(ModuleSourceGraph);
    const ModuleDeclarationOrigin* find(const Decl*) const;
    const ModuleIntentDocument* document(size_t) const;
    const std::string* source_path(size_t) const;
    size_t declaration_count() const { return origins_.size(); }

private:
    ModuleSourceGraph graph_;
    std::map<const Decl*, ModuleDeclarationOrigin> origins_;
};
}

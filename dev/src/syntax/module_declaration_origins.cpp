// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_declaration_origins.h"
#include <utility>

namespace syntax {
bool ModuleDeclarationOrigins::assign(ModuleSourceGraph graph) {
    // Clear references before releasing their arena owner.
    origins_.clear();
    graph_ = {};
    if (graph.nodes.empty()) return false;
    std::map<const Decl*,ModuleDeclarationOrigin> pending;
    for (size_t i=0;i<graph.nodes.size();++i) {
        const auto& node=graph.nodes[i];
        if (!node || !node->syntax || node->document.introducer.kind!="module-interface" ||
            !node->document.introducer.complete_introducer || node->document.introducer.name.empty() ||
            node->source_edges.size()!=node->document.imports.size()) return false;
        for (size_t target:node->source_edges)
            if (target>=graph.nodes.size() || !graph.nodes[target]) return false;
        for (const auto& declaration:node->document.declarations) {
            if (!declaration.declaration) return false;
            if (!pending.emplace(declaration.declaration,ModuleDeclarationOrigin{
                i,declaration.export_location,declaration.form}).second) return false;
        }
    }
    graph_=std::move(graph);
    origins_=std::move(pending);
    return true;
}
const ModuleDeclarationOrigin* ModuleDeclarationOrigins::find(const Decl* declaration) const {
    auto found=origins_.find(declaration);
    return found==origins_.end()?nullptr:&found->second;
}
const ModuleIntentDocument* ModuleDeclarationOrigins::document(size_t unit) const {
    return unit<graph_.nodes.size()?&graph_.nodes[unit]->document:nullptr;
}
const std::string* ModuleDeclarationOrigins::source_path(size_t unit) const {
    return unit<graph_.nodes.size()?&graph_.nodes[unit]->path:nullptr;
}
}

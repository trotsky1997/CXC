#include "sema_scope_columns.hpp"

#include <algorithm>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace cxc { namespace gpu_compile {
namespace {

bool simple_kind(sema::BindingKind kind) noexcept {
    return kind == sema::BindingKind::Type || kind == sema::BindingKind::TypeAlias ||
           kind == sema::BindingKind::Enumerator || kind == sema::BindingKind::Variable ||
           kind == sema::BindingKind::Parameter || kind == sema::BindingKind::TemplateValue;
}

void visit_scope(const sema::Scope* scope, std::uint32_t parent,
                 IdentifierSpelling spelling, ScopeColumns& out,
                 std::unordered_map<const sema::Scope*, std::uint32_t>& ids,
                 std::unordered_map<std::string, std::uint32_t>& name_ids,
                 std::unordered_set<std::uint32_t>& source_ids,
                 std::string& error) {
    if (!scope || !error.empty()) return;
    if (ids.find(scope) != ids.end()) { error = "scope child tree contains a cycle or repeated scope"; return; }
    if (!source_ids.insert(scope->id).second) { error = "semantic scope IDs are not unique"; return; }
    if (out.scopes.size() >= lookup_root) { error = "too many scopes for dense IDs"; return; }

    const auto dense = static_cast<std::uint32_t>(out.scopes.size());
    ids.emplace(scope, dense);
    std::uint32_t flags = scope->directives ? scope_has_using_directives : scope_supported;
    if (scope->kind == sema::ScopeKind::Class) {
        const auto* entity = static_cast<const sema::ClassEntity*>(scope->entity);
        if (entity && entity->bases) flags |= scope_has_class_bases;
    }
    if (scope->kind == sema::ScopeKind::TemplateParameters || scope->bridge ||
        scope->using_members || scope->default_parameters || scope->concrete_members ||
        scope->c_prototype_parameters || scope->c_definition_parameters)
        flags |= scope_has_complex_scope;
    out.scopes.push_back(ScopeColumn{scope->id, parent, flags});
    out.parents.push_back(parent);

    // Count same-spelling bindings first. Any multiplicity (especially a
    // function overload set) is outside the one-row-per-name lookup contract.
    std::unordered_map<std::string, std::uint32_t> counts;
    for (const sema::Binding* b = scope->bindings; b; b = b->next) {
        if (!b->name || !spelling) continue;
        const char* text = spelling(b->name);
        if (text && *text) ++counts[std::string(text)];
    }
    for (const sema::Binding* b = scope->bindings; b; b = b->next) {
        if (!b->name || !spelling) { flags |= scope_has_complex_binding; continue; }
        const char* raw = spelling(b->name);
        if (!raw || !*raw) { flags |= scope_has_complex_binding; continue; }
        const std::string name(raw);
        if (counts[name] > 1) {
            flags |= (b->kind == sema::BindingKind::Function ? scope_has_overloads : scope_has_complex_binding);
            continue;
        }
        if (!simple_kind(b->kind) || b->hidden || b->invisible || b->introduced_by_using ||
            b->dependent || b->value_dependent) {
            flags |= scope_has_complex_binding;
            continue;
        }
        auto found = name_ids.find(name);
        std::uint32_t name_id;
        if (found == name_ids.end()) {
            if (out.names.size() >= lookup_root) { error = "too many names for dense IDs"; return; }
            name_id = static_cast<std::uint32_t>(out.names.size());
            out.names.push_back(name);
            name_ids.emplace(name, name_id);
        } else name_id = found->second;
        if (out.binding_origins.size() >= lookup_root) { error = "too many bindings for dense IDs"; return; }
        const auto symbol = static_cast<std::uint32_t>(out.binding_origins.size());
        out.binding_origins.push_back(b);
        out.rows.push_back(SymbolRow{name_id, dense, symbol});
    }
    out.scopes[dense].unsupported = flags;
    if (flags) out.unsupported_scopes.push_back(dense);
    for (const sema::Scope* child = scope->children; child; child = child->next_sibling)
        visit_scope(child, dense, spelling, out, ids, name_ids, source_ids, error);
}

} // namespace

Outcome<ScopeColumns> flatten_scope_columns(const sema::SemanticGraph& graph,
                                             IdentifierSpelling spelling) {
    Outcome<ScopeColumns> result;
    if (!graph.global) { result.error = "semantic graph has no global scope"; return result; }
    if (!spelling) { result.error = "identifier spelling resolver is null"; return result; }
    std::unordered_map<const sema::Scope*, std::uint32_t> ids;
    std::unordered_map<std::string, std::uint32_t> name_ids;
    std::unordered_set<std::uint32_t> source_ids;
    visit_scope(graph.global, lookup_root, spelling, result.value, ids, name_ids, source_ids, result.error);
    return result;
}

} } // namespace cxc::gpu_compile

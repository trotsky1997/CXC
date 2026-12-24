// Source-only fixtures for the scope-column adapter. These describe semantic
// records rather than parsing source text, so they can be wired to a graph
// fixture owned by the semantic test harness without a lexer or compiler run.
#include "sema_scope_columns.hpp"

namespace cxc { namespace gpu_compile { namespace fixtures {

struct BindingFixture {
    const char* spelling;
    sema::BindingKind kind;
    bool hidden;
    bool invisible;
    bool introduced_by_using;
};

struct ScopeFixture {
    sema::ScopeKind kind;
    std::uint32_t source_id;
    std::uint32_t parent_fixture_id;
    const BindingFixture* bindings;
    std::uint32_t binding_count;
    std::uint32_t unsupported_flags;
};

// Represents: namespace scope { int outer; } ; function scope { int local; }
// The semantic harness materializes these as Scope and Binding records, then
// calls flatten_scope_columns with its Identifier spelling accessor.
constexpr BindingFixture lexical_bindings[] = {
    {"outer", sema::BindingKind::Variable, false, false, false},
    {"local", sema::BindingKind::Variable, false, false, false}
};
constexpr ScopeFixture lexical_scopes[] = {
    {sema::ScopeKind::Namespace, 1, lookup_root, &lexical_bindings[0], 1, scope_supported},
    {sema::ScopeKind::Function, 2, 0, &lexical_bindings[1], 1, scope_supported}
};

// Represents a using-directive and a class with a base. Both remain explicit
// unsupported-scope fixtures because lexical parent walking cannot model them.
constexpr ScopeFixture unsupported_scopes[] = {
    {sema::ScopeKind::Namespace, 3, lookup_root, nullptr, 0, scope_has_using_directives},
    {sema::ScopeKind::Class, 4, 3, nullptr, 0, scope_has_class_bases}
};

static_assert(lexical_scopes[1].parent_fixture_id == 0, "fixture parent must precede child");
static_assert(unsupported_scopes[0].unsupported_flags & scope_has_using_directives, "directive fixture");
static_assert(unsupported_scopes[1].unsupported_flags & scope_has_class_bases, "base fixture");

} } } // namespace cxc::gpu_compile::fixtures

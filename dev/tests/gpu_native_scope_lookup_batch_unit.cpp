#include "../src/gpu_compile/native_scope_lookup_batch.hpp"

#include <cassert>
#include <string_view>
#include <vector>

namespace {

using namespace cxc::gpu_compile;

// Opaque identifier tokens are used only as keys by the spelling callback.
// No Identifier object is dereferenced by this fixture.
const char outer_token[] = "outer";
const char local_token[] = "local";
const char shadow_token[] = "shadow";
const char hidden_token[] = "hidden";

const Identifier* token(const char* text) noexcept {
    return reinterpret_cast<const Identifier*>(text);
}

const char* spelling(const Identifier* name) noexcept {
    if (name == token(outer_token)) return outer_token;
    if (name == token(local_token)) return local_token;
    if (name == token(shadow_token)) return shadow_token;
    if (name == token(hidden_token)) return hidden_token;
    return nullptr;
}

struct GraphFixture {
    sema::SemanticGraph graph;
    sema::Scope root{};
    sema::Scope function{};
    sema::Scope inner{};
    sema::Scope unsupported{};
    sema::Binding outer_binding{};
    sema::Binding local_binding{};
    sema::Binding shadow_binding{};
    sema::Binding hidden_binding{};

    GraphFixture() {
        root.id = 41;
        root.kind = sema::ScopeKind::Namespace;
        function.id = 7;
        function.kind = sema::ScopeKind::Function;
        inner.id = 103;
        inner.kind = sema::ScopeKind::Function;
        unsupported.id = 88;
        unsupported.kind = sema::ScopeKind::Namespace;
        graph.global = &root;
        root.children = &function;
        function.children = &inner;
        function.next_sibling = &unsupported;

        outer_binding.name = token(outer_token);
        outer_binding.kind = sema::BindingKind::Variable;
        root.bindings = &outer_binding;
        local_binding.name = token(local_token);
        local_binding.kind = sema::BindingKind::Variable;
        function.bindings = &local_binding;
        shadow_binding.name = token(outer_token);
        shadow_binding.kind = sema::BindingKind::Variable;
        inner.bindings = &shadow_binding;
        hidden_binding.name = token(hidden_token);
        hidden_binding.kind = sema::BindingKind::Variable;
        hidden_binding.hidden = true;
        unsupported.bindings = &hidden_binding;
    }
};

void lexical_batch() {
    GraphFixture fixture;
    auto built = NativeScopeLookupBatch::build(fixture.graph, spelling);
    assert(built.error.empty());
    const auto& index = built.value;
    const std::vector<NativeScopeQuery> queries{
        {7, "outer"}, {103, "outer"}, {103, "local"}, {41, "local"},
        {88, "hidden"}, {88, "never_in_columns"}, {7, "never_in_columns"},
        {999, "outer"}, {41, ""}, {41, "outer"}, {103, "outer"}
    };
    auto result = index.lookup(queries);
    assert(result.error.empty());
    const auto& r = result.value;
    assert(r.size() == queries.size());
    assert(r[0].state == ScopeNameState::found && r[0].binding == &fixture.outer_binding);
    assert(r[0].scope_id == 41 && r[0].match_count == 1);
    assert(r[1].binding == &fixture.shadow_binding && r[1].scope_id == 103);
    assert(r[2].binding == &fixture.local_binding && r[2].scope_id == 7);
    assert(r[3].state == ScopeNameState::missing && !r[3].binding);
    assert(r[4].state == ScopeNameState::unsupported && r[4].scope_id == 88);
    assert((r[4].unsupported & scope_has_complex_binding) != 0);
    assert(r[4].needs_native_lookup() && !r[4].binding);
    assert(r[5].state == ScopeNameState::unsupported && r[5].needs_native_lookup());
    assert(r[6].state == ScopeNameState::missing && !r[6].needs_native_lookup());
    assert(r[7].state == ScopeNameState::invalid_scope && r[7].needs_native_lookup());
    assert(r[8].state == ScopeNameState::invalid_name && r[8].needs_native_lookup());
    assert(r[9].binding == &fixture.outer_binding && r[10].binding == &fixture.shadow_binding);
    auto empty = index.lookup({});
    assert(empty.error.empty() && empty.value.empty());
    auto again = index.lookup({{103, std::string_view("local", 5)}});
    assert(again.error.empty() && again.value[0].binding == &fixture.local_binding);
}

void unsupported_stops_parent_walk() {
    GraphFixture fixture;
    fixture.local_binding.hidden = true;
    auto built = NativeScopeLookupBatch::build(fixture.graph, spelling);
    assert(built.error.empty());
    auto result = built.value.lookup({{103, "local"}, {103, "outer"}, {7, "outer"}});
    assert(result.error.empty());
    assert(result.value[0].state == ScopeNameState::unsupported);
    assert(result.value[0].scope_id == 7 && !result.value[0].binding);
    assert(result.value[1].binding == &fixture.shadow_binding);
    assert(result.value[2].state == ScopeNameState::unsupported);
    assert(result.value[2].scope_id == 7);
}

void malformed_graphs() {
    GraphFixture fixture;
    auto no_spelling = NativeScopeLookupBatch::build(fixture.graph, nullptr);
    assert(!no_spelling.error.empty());
    fixture.inner.id = fixture.root.id;
    auto duplicate = NativeScopeLookupBatch::build(fixture.graph, spelling);
    assert(!duplicate.error.empty());
    fixture.inner.id = 103;
    fixture.inner.children = &fixture.root;
    auto cycle = NativeScopeLookupBatch::build(fixture.graph, spelling);
    assert(!cycle.error.empty());
    fixture.inner.children = nullptr;
    fixture.graph.global = nullptr;
    auto no_root = NativeScopeLookupBatch::build(fixture.graph, spelling);
    assert(!no_root.error.empty());
}

void backend_validation() {
    GraphFixture fixture;
    auto built = NativeScopeLookupBatch::build(fixture.graph, spelling);
    assert(built.error.empty());
    auto invalid = built.value.lookup({{41, "outer"}}, static_cast<NativeScopeBackend>(-1));
    assert(!invalid.error.empty() && invalid.value.empty());
}

} // namespace

// Register this source with the host unit-test executable, or define
// CXC_NATIVE_SCOPE_LOOKUP_UNIT_MAIN for a standalone assertion-based test.
void gpu_native_scope_lookup_batch_unit() {
    lexical_batch();
    unsupported_stops_parent_walk();
    malformed_graphs();
    backend_validation();
}

#ifdef CXC_NATIVE_SCOPE_LOOKUP_UNIT_MAIN
int main() {
    gpu_native_scope_lookup_batch_unit();
}
#endif

#include "sema/editor_declaration_facts.h"

#include "sema/semantic_graph.h"

namespace sema {

bool EditorDeclarationFactsUnitTest()
{
    const auto empty = GetEditorDeclarationFacts(static_cast<const Entity*>(nullptr));
    if (empty.entity || empty.owner || empty.storage || empty.is_variable || empty.is_function)
        return false;

    VariableEntity variable{};
    variable.kind = EntityKind::Variable;
    variable.is_static = true;
    variable.is_extern = true;
    variable.is_thread_local = true;
    variable.is_constexpr = true;

    Binding binding{};
    binding.entity = &variable;
    auto facts = GetEditorDeclarationFacts(binding);
    if (facts.entity != &variable || facts.owner != variable.owner || !facts.is_variable ||
        facts.is_function || !facts.has_storage(EditorStorageFact::Static) ||
        !facts.has_storage(EditorStorageFact::Extern) ||
        !facts.has_storage(EditorStorageFact::ThreadLocal) ||
        facts.has_storage(EditorStorageFact::Member) ||
        facts.constexpr_state != EditorFactState::Yes)
        return false;

    variable.is_static = false;
    variable.is_extern = false;
    variable.is_thread_local = false;
    variable.is_constexpr = false;
    variable.member = true;
    facts = GetEditorDeclarationFacts(binding);
    if (facts.storage != static_cast<uint8_t>(EditorStorageFact::Member) ||
        facts.constexpr_state != EditorFactState::No)
        return false;

    variable.member = false;
    facts = GetEditorDeclarationFacts(binding);
    if (facts.storage != 0)
        return false;

    Type function_type{};
    function_type.kind = TypeKind::Function;
    FunctionEntity function{};
    function.kind = EntityKind::Function;
    function.type = &function_type;
    binding.entity = &function;
    facts = GetEditorDeclarationFacts(binding);
    if (!facts.is_function || facts.is_variable ||
        facts.noexcept_state != EditorFactState::No)
        return false;

    Type specification{};
    specification.kind = TypeKind::Value;
    specification.bound = 1;
    function_type.owner = &specification;
    facts = GetEditorDeclarationFacts(binding);
    if (facts.noexcept_state != EditorFactState::Yes)
        return false;

    specification.bound = 0;
    facts = GetEditorDeclarationFacts(binding);
    if (facts.noexcept_state != EditorFactState::No)
        return false;

    specification.kind = TypeKind::TemplateParameter;
    facts = GetEditorDeclarationFacts(binding);
    if (facts.noexcept_state != EditorFactState::Unknown)
        return false;

    function.type = nullptr;
    facts = GetEditorDeclarationFacts(binding);
    if (facts.noexcept_state != EditorFactState::Unknown)
        return false;

    Entity other{};
    other.kind = EntityKind::Enumerator;
    binding.entity = &other;
    facts = GetEditorDeclarationFacts(binding);
    if (facts.entity != &other || facts.is_variable || facts.is_function || facts.storage ||
        facts.constexpr_state != EditorFactState::Unknown ||
        facts.noexcept_state != EditorFactState::Unknown)
        return false;

    binding.entity = nullptr;
    return GetEditorDeclarationFacts(binding).entity == nullptr;
}

} // namespace sema

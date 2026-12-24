#include "sema/editor_declaration_facts.h"

#include "sema/semantic_graph.h"

namespace sema {
namespace {

void AddStorage(EditorDeclarationFacts& facts, EditorStorageFact fact)
{
    facts.storage |= static_cast<uint8_t>(fact);
}

EditorFactState FunctionNoexcept(const Type* type)
{
    if (!type || type->kind != TypeKind::Function)
        return EditorFactState::Unknown;

    // A null owner represents a potentially throwing function. A Value
    // owner records the evaluated noexcept specification.
    if (!type->owner)
        return EditorFactState::No;
    if (type->owner->kind != TypeKind::Value)
        return EditorFactState::Unknown;
    return type->is_nothrow_function() ? EditorFactState::Yes
                                      : EditorFactState::No;
}

} // namespace

EditorDeclarationFacts GetEditorDeclarationFacts(const Entity* entity)
{
    EditorDeclarationFacts facts;
    facts.entity = entity;
    if (!entity)
        return facts;

    facts.owner = entity->owner;
    switch (entity->kind)
    {
    case EntityKind::Variable:
    {
        const auto* variable = static_cast<const VariableEntity*>(entity);
        facts.is_variable = true;
        if (variable->is_static)
            AddStorage(facts, EditorStorageFact::Static);
        if (variable->is_extern)
            AddStorage(facts, EditorStorageFact::Extern);
        if (variable->is_thread_local)
            AddStorage(facts, EditorStorageFact::ThreadLocal);
        if (variable->member)
            AddStorage(facts, EditorStorageFact::Member);
        facts.constexpr_state = variable->is_constexpr
            ? EditorFactState::Yes : EditorFactState::No;
        break;
    }
    case EntityKind::Function:
    {
        const auto* function = static_cast<const FunctionEntity*>(entity);
        facts.is_function = true;
        if (function->is_static) AddStorage(facts, EditorStorageFact::Static);
        if (function->member) AddStorage(facts, EditorStorageFact::Member);
        facts.constexpr_state = function->is_constexpr
            ? EditorFactState::Yes : EditorFactState::No;
        facts.noexcept_state = FunctionNoexcept(entity->type);
        break;
    }
    default:
        break;
    }
    return facts;
}

EditorDeclarationFacts GetEditorDeclarationFacts(const Binding& binding)
{
    return GetEditorDeclarationFacts(binding.entity);
}

} // namespace sema

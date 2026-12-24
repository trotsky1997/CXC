#pragma once

#include <cstdint>

#include "sema/entity_records.h"

namespace sema {

struct Binding;

// Storage facts can overlap, notably thread_local with static or extern.
enum class EditorStorageFact : uint8_t
{
    None        = 0,
    Static      = 1 << 0,
    Extern      = 1 << 1,
    ThreadLocal = 1 << 2,
    Member      = 1 << 3
};

enum class EditorFactState : uint8_t
{
    Unknown,
    No,
    Yes
};

struct EditorDeclarationFacts
{
    const Entity* entity = nullptr;
    const Scope* owner = nullptr;
    uint8_t storage = 0;
    bool is_variable = false;
    bool is_function = false;
    EditorFactState constexpr_state = EditorFactState::Unknown;
    EditorFactState noexcept_state = EditorFactState::Unknown;

    bool has_storage(EditorStorageFact fact) const
    {
        const auto mask = static_cast<uint8_t>(fact);
        return mask != 0 && (storage & mask) == mask;
    }
};

// The returned entity and owner are borrowed from the semantic graph.
// Storage bits describe recorded VariableEntity flags. Their absence alone
// does not establish automatic storage duration.
EditorDeclarationFacts GetEditorDeclarationFacts(const Entity* entity);
EditorDeclarationFacts GetEditorDeclarationFacts(const Binding& binding);

bool EditorDeclarationFactsUnitTest();

} // namespace sema

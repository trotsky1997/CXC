#pragma once

#include <cstdint>

#include "sema/editor_lifetime_facts.h"

namespace sema {

struct Scope;
struct Type;

enum class EditorReferenceResultKind : uint8_t
{
    Unknown,
    LValueReference,
    RValueReference
};

struct EditorReferenceOwnerLocation
{
    uint32_t location = 0;
    bool known = false;
};

// The frontend may supply the original location of a scope's owning syntax.
// An unavailable location must be returned as an unknown value.
using EditorReferenceOwnerLocator = EditorReferenceOwnerLocation (*)(
    const Scope&, const void* context);

// Graph pointers are borrowed and remain valid only while the analyzed graph
// lives. The origin pointer identifies the actual entity in that graph.
struct EditorLocalReferenceReturn
{
    EditorReferenceResultKind result = EditorReferenceResultKind::Unknown;
    const Type* result_type = nullptr;
    const Entity* origin = nullptr;
    const Scope* owner = nullptr;
    EditorReferenceOwnerLocation owner_location;

    bool known() const { return origin != nullptr; }
};

// Observes a direct return of a known automatic local by reference. The
// established dangling-return classifier determines whether the origin is
// eligible. Unresolved or unsupported expressions produce an empty record.
EditorLocalReferenceReturn ObserveEditorLocalReferenceReturn(
    const syntax::ValueStmt& statement,
    EditorReferenceOwnerLocator locate_owner = nullptr,
    const void* context = nullptr);

bool EditorReferenceContractUnitTest();

} // namespace sema

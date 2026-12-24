#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "sema/entity_records.h"
#include "sema/editor_declaration_facts.h"

struct Identifier;
namespace syntax { struct Expr; }

namespace sema {

struct Binding;
struct ExprFacts;

// IDs are meaningful only together with the caller's translation-unit identity.
// Zero is reserved for an absent entity.
using EditorEntityId = uint64_t;
using EditorUnitId = std::string;

// Positions are the original syntax-tree locations supplied by the producer.
// An observation must describe one actual declaration or one analyzed name use.
enum class EditorObservationKind : uint8_t
{
    Declaration,
    Reference
};

struct EditorObservation
{
    EditorObservationKind kind = EditorObservationKind::Declaration;
    uint32_t location = 0;
    const Binding* binding = nullptr;
    const ExprFacts* expression = nullptr;
    bool discardedNonvoidCall = false;
    const Entity* danglingReturnObject = nullptr;
    const Type* danglingReturnType = nullptr;
    const syntax::Expr* source_expression = nullptr;
	// Set only from an actual parser name token, never from semantic entity
	// spelling paired with an expression/declaration's approximate start.
	const Identifier* written_identifier = nullptr;
};

struct EditorEntityRow
{
    EditorEntityId id = 0;
    EntityKind kind = EntityKind::Namespace;
    std::string name;
    uint8_t storage = 0;
    bool is_variable = false;
    bool is_function = false;
    EditorFactState constexpr_state = EditorFactState::Unknown;
    EditorFactState noexcept_state = EditorFactState::Unknown;
};

struct EditorOccurrenceRow
{
    EditorObservationKind kind = EditorObservationKind::Declaration;
    uint32_t location = 0;
    EditorEntityId entity = 0;
};

// All returned data owns its storage and remains valid after the semantic arena
// and syntax tree are destroyed. IDs are local to this particular result.
struct EditorEntityTable
{
    EditorUnitId unit;
    std::vector<EditorEntityRow> entities;
    std::vector<EditorOccurrenceRow> occurrences;

    void clear();
};

// The frontend supplies its identifier spelling accessor. The returned string
// is copied into the result. Null identifiers are never passed to the accessor.
using EditorIdentifierSpelling = std::function<std::string(const Identifier*)>;

// Replaces output completely. Observations are processed in input order, and
// only resolved associations are retained. Declaration observations use
// Binding::entity; reference observations use ExprFacts::entity. Unresolved
// overload sets are omitted. The input graph must remain alive during this call.
void BuildEditorEntityTable(const EditorUnitId& unit,
                            const std::vector<EditorObservation>& observations,
                            const EditorIdentifierSpelling& spelling,
                            EditorEntityTable& output);

// Small in-memory source-unit test; requires no parser or semantic arena.
bool EditorEntitiesUnitTest();

} // namespace sema

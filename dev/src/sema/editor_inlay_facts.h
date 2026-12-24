#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "sema/editor_entities.h"
#include "sema/editor_type_identity.h"

namespace sema {

// The producer supplies source syntax facts and the semantic association made
// by analysis. In particular, an AutoDeclaration must refer to a declaration
// whose source actually contains a deduced auto type.
enum class EditorInlayKind : uint8_t
{
    AutoDeclaration,
    Argument
};

struct EditorInlayObservation
{
    EditorInlayKind kind = EditorInlayKind::AutoDeclaration;
    // Original syntax-tree position of the declared name or argument.
    uint32_t location = 0;
    // AutoDeclaration uses the declaration binding. Argument uses the
    // parameter binding of the selected callable, when analysis resolved it.
    const Binding* binding = nullptr;
    // Argument uses the analyzed argument expression. Unused for declarations.
    const ExprFacts* expression = nullptr;
};

struct EditorInlayFact
{
    EditorInlayKind kind = EditorInlayKind::AutoDeclaration;
    uint32_t location = 0;
    // Snapshot-local entity identity. Zero means no associated entity.
    EditorEntityId entity = 0;
    // Snapshot-local type identity. Zero means unavailable.
    uint32_t type = 0;
    std::string typeSpelling;
    // Declared name or resolved parameter name. Empty for unnamed parameters.
    std::string name;
};

struct EditorInlayFacts
{
    EditorUnitId unit;
    std::vector<EditorInlayFact> facts;
};

// One instance belongs to one live semantic snapshot. Entity and type IDs
// remain stable across calls on this instance. Destroy it before releasing
// the semantic arena. Returned facts own their strings and contain no graph
// pointers. IDs must be interpreted within this instance's snapshot and unit.
class EditorInlayCollector
{
public:
    explicit EditorInlayCollector(EditorUnitId unit, std::size_t typeCapacity = 65535);

    EditorInlayCollector(const EditorInlayCollector&) = delete;
    EditorInlayCollector& operator=(const EditorInlayCollector&) = delete;

    // Preserves observation order. Unresolved declarations and arguments
    // without a resolved parameter are omitted. The spelling callback is used
    // only for non-null identifiers without a binding label.
    EditorInlayFacts collect(const std::vector<EditorInlayObservation>& observations,
                             const EditorIdentifierSpelling& spelling);

private:
    EditorEntityId entityId(const Entity* entity);
    const EditorTypeRow* typeRow(uint32_t id) const;

    EditorUnitId unit_;
    EditorTypeTable types_;
    std::unordered_map<const Entity*, EditorEntityId> entities_;
};

// Exercises collection using native semantic records without a parser.
bool EditorInlayFactsUnitTest();

} // namespace sema

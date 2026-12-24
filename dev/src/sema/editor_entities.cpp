#include "sema/editor_entities.h"

#include <limits>
#include <stdexcept>
#include <utility>

#include "sema/expression_facts.h"
#include "sema/semantic_graph.h"

namespace sema {
namespace {

struct EntityIdentity
{
    const Entity* entity;
    EditorEntityId id;
};

const Entity* ResolvedEntity(const EditorObservation& observation)
{
    switch (observation.kind)
    {
    case EditorObservationKind::Declaration:
        return observation.binding ? observation.binding->entity : nullptr;
    case EditorObservationKind::Reference:
        if (!observation.expression || (observation.expression->flags & kOverloadSet))
            return nullptr;
        return observation.expression->entity;
    }
    return nullptr;
}

std::string EntityName(const Entity& entity, const EditorObservation& observation,
                       const EditorIdentifierSpelling& spelling)
{
    if (entity.name && spelling)
        return spelling(entity.name);
    // Some declarations have a presentation label instead of an identifier.
    // A using-declaration's label can describe the introducing binding, so it
    // must not be used as the canonical entity's name.
    if (!entity.name && observation.kind == EditorObservationKind::Declaration &&
        observation.binding && !observation.binding->introduced_by_using &&
        observation.binding->label)
        return observation.binding->label;
    return {};
}

} // namespace

void EditorEntityTable::clear()
{
    unit.clear();
    entities.clear();
    occurrences.clear();
}

void BuildEditorEntityTable(const EditorUnitId& unit,
                            const std::vector<EditorObservation>& observations,
                            const EditorIdentifierSpelling& spelling,
                            EditorEntityTable& output)
{
    // Build independently so an exception cannot leave a partially built table.
    EditorEntityTable result;
    result.unit = unit;
    std::vector<EntityIdentity> identities;

    for (const EditorObservation& observation : observations)
    {
        const Entity* entity = ResolvedEntity(observation);
        if (!entity)
            continue;

        EditorEntityId id = 0;
        for (const EntityIdentity& identity : identities)
        {
            if (identity.entity == entity)
            {
                id = identity.id;
                break;
            }
        }

        if (!id)
        {
            if (result.entities.size() >= std::numeric_limits<EditorEntityId>::max())
                throw std::length_error("editor entity ID space exhausted");
            id = static_cast<EditorEntityId>(result.entities.size()) + 1;
            const auto facts = GetEditorDeclarationFacts(entity);
            EditorEntityRow row;
            row.id = id;
            row.kind = entity->kind;
            row.name = EntityName(*entity, observation, spelling);
            row.storage = facts.storage;
            row.is_variable = facts.is_variable;
            row.is_function = facts.is_function;
            row.constexpr_state = facts.constexpr_state;
            row.noexcept_state = facts.noexcept_state;
            result.entities.push_back(std::move(row));
            identities.push_back({entity, id});
        }
        else
        {
            // A later declaration may provide a label for an entity first
            // encountered through a reference without a printable name.
            EditorEntityRow& row = result.entities[static_cast<size_t>(id - 1)];
            if (row.name.empty() && observation.kind == EditorObservationKind::Declaration)
                row.name = EntityName(*entity, observation, spelling);
        }
        result.occurrences.push_back({observation.kind, observation.location, id});
    }

    output = std::move(result);
}

} // namespace sema

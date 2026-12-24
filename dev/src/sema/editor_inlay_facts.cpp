#include "sema/editor_inlay_facts.h"

#include <utility>

#include "sema/expression_facts.h"
#include "sema/semantic_graph.h"

namespace sema {

EditorInlayCollector::EditorInlayCollector(EditorUnitId unit, std::size_t typeCapacity)
    : unit_(std::move(unit)), types_(typeCapacity)
{}

EditorEntityId EditorInlayCollector::entityId(const Entity* entity)
{
    if (entity == nullptr)
        return 0;
    const auto found = entities_.find(entity);
    if (found != entities_.end())
        return found->second;
    const auto id = static_cast<EditorEntityId>(entities_.size()) + 1;
    entities_.emplace(entity, id);
    return id;
}

const EditorTypeRow* EditorInlayCollector::typeRow(uint32_t id) const
{
    if (id == 0)
        return nullptr;
    for (const auto& row : types_.rows())
        if (row.id == id)
            return &row;
    return nullptr;
}

EditorInlayFacts EditorInlayCollector::collect(
    const std::vector<EditorInlayObservation>& observations,
    const EditorIdentifierSpelling& spelling)
{
    EditorInlayFacts result;
    result.unit = unit_;
    result.facts.reserve(observations.size());

    for (const auto& observation : observations)
    {
        const Binding* binding = observation.binding;
        if (binding == nullptr || binding->entity == nullptr)
            continue;

        const Type* type = nullptr;
        switch (observation.kind)
        {
        case EditorInlayKind::AutoDeclaration:
            // The producer identifies auto syntax. The binding carries the
            // declaration's deduced type, including its declared qualifiers.
            type = binding->type;
            if (type == nullptr)
                continue;
            break;
        case EditorInlayKind::Argument:
            // A parameter name belongs to the selected declaration. An
            // expression's entity can instead name the callee or an operand.
            if (binding->kind != BindingKind::Parameter || observation.expression == nullptr)
                continue;
            type = observation.expression->type;
            break;
        default:
            continue;
        }

        EditorInlayFact fact;
        fact.kind = observation.kind;
        fact.location = observation.location;
        fact.entity = entityId(binding->entity);
        fact.type = types_.intern(type);
        if (const auto* row = typeRow(fact.type))
            fact.typeSpelling = row->spelling;
        if (binding->label != nullptr)
            fact.name = binding->label;
        else if (binding->name != nullptr && spelling)
            fact.name = spelling(binding->name);

        result.facts.push_back(std::move(fact));
    }
    return result;
}

} // namespace sema

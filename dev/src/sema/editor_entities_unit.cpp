#include "sema/editor_entities.h"

#include "sema/expression_facts.h"
#include "sema/semantic_graph.h"

namespace sema {

bool EditorEntitiesUnitTest()
{
    // Distinct semantic entities can have the same printed name. Multiple
    // declarations and references can designate the very same entity.
    Entity first{};
    first.kind = EntityKind::Variable;
    Entity second{};
    second.kind = EntityKind::Variable;

    Binding declaration{};
    declaration.kind = BindingKind::Variable;
    declaration.entity = &first;
    declaration.label = "value";

    Binding redeclaration{};
    redeclaration.kind = BindingKind::Variable;
    redeclaration.entity = &first;
    redeclaration.label = "value";

    Binding other{};
    other.kind = BindingKind::Variable;
    other.entity = &second;
    other.label = "value";

    ExprFacts reference{};
    reference.entity = &first;
    ExprFacts unresolved{};
    unresolved.entity = &second;
    unresolved.flags = kOverloadSet;
    ExprFacts absent{};

    const std::vector<EditorObservation> observations = {
        {EditorObservationKind::Declaration, 10, &declaration, nullptr},
        {EditorObservationKind::Declaration, 20, &redeclaration, nullptr},
        {EditorObservationKind::Reference, 30, nullptr, &reference},
        {EditorObservationKind::Declaration, 40, &other, nullptr},
        {EditorObservationKind::Reference, 50, nullptr, &unresolved},
        {EditorObservationKind::Reference, 60, nullptr, &absent},
        {EditorObservationKind::Declaration, 70, nullptr, nullptr}
    };

    EditorEntityTable table;
    BuildEditorEntityTable("unit-a", observations, {}, table);
    if (table.unit != "unit-a" || table.entities.size() != 2 || table.occurrences.size() != 4)
        return false;
    if (table.entities[0].id != 1 || table.entities[1].id != 2 ||
        table.entities[0].kind != EntityKind::Variable ||
        table.entities[0].name != "value" || table.entities[1].name != "value")
        return false;
    if (table.occurrences[0].entity != 1 || table.occurrences[1].entity != 1 ||
        table.occurrences[2].entity != 1 || table.occurrences[3].entity != 2 ||
        table.occurrences[2].location != 30 ||
        table.occurrences[2].kind != EditorObservationKind::Reference)
        return false;

    // Rebuilding replaces all owned rows and starts a fresh ID space.
    BuildEditorEntityTable("unit-b", {{EditorObservationKind::Declaration, 90, &other, nullptr}}, {}, table);
    if (table.unit != "unit-b" || table.entities.size() != 1 ||
        table.entities[0].id != 1 || table.occurrences.size() != 1 ||
        table.occurrences[0].entity != 1 || table.occurrences[0].location != 90)
        return false;
    table.clear();
    return table.unit.empty() && table.entities.empty() && table.occurrences.empty();
}

} // namespace sema

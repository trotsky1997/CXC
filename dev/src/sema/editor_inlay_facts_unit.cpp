#include "sema/editor_inlay_facts.h"

#include "sema/expression_facts.h"
#include "sema/semantic_graph.h"

namespace sema {

bool EditorInlayFactsUnitTest()
{
    Entity variable{};
    Entity parameter{};
    Binding declaration{};
    declaration.kind = BindingKind::Variable;
    declaration.entity = &variable;
    declaration.label = "value";

    Binding argumentParameter{};
    argumentParameter.kind = BindingKind::Parameter;
    argumentParameter.entity = &parameter;
    argumentParameter.label = "count";

    ExprFacts argument{};
    argument.entity = &variable;

    EditorInlayObservation first;
    first.kind = EditorInlayKind::Argument;
    first.location = 17;
    first.binding = &argumentParameter;
    first.expression = &argument;

    EditorInlayObservation second = first;
    second.location = 29;

    EditorInlayObservation unresolved = first;
    unresolved.binding = nullptr;
    EditorInlayObservation wrongBinding = first;
    wrongBinding.binding = &declaration;
    EditorInlayObservation missingExpression = first;
    missingExpression.expression = nullptr;

    // A declaration with no analyzed type must not produce an auto hint.
    EditorInlayObservation undeduced;
    undeduced.kind = EditorInlayKind::AutoDeclaration;
    undeduced.location = 4;
    undeduced.binding = &declaration;

    EditorInlayCollector collector("unit");
    const auto facts = collector.collect(
        {first, unresolved, wrongBinding, missingExpression, undeduced, second}, {});
    if (facts.unit != "unit" || facts.facts.size() != 2)
        return false;
    const auto& a = facts.facts[0];
    const auto& b = facts.facts[1];
    if (a.kind != EditorInlayKind::Argument || a.location != 17 || b.location != 29 ||
        a.name != "count" || b.name != "count" || a.entity == 0 || a.entity != b.entity ||
        a.type != 0 || !a.typeSpelling.empty())
        return false;

    // Identity survives a second collection, and returned strings are owned.
    argumentParameter.label = nullptr;
    const auto again = collector.collect({second}, {});
    return again.facts.size() == 1 && again.facts[0].entity == a.entity &&
           again.facts[0].name.empty() && a.name == "count" &&
           collector.collect({}, {}).facts.empty();
}

} // namespace sema

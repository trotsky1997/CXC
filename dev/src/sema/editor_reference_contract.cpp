#include "sema/editor_reference_contract.h"
#include "sema/semantic_graph.h"
#include "sema/expression_facts.h"
#include "syntax/ast_statements.h"

namespace sema {

EditorLocalReferenceReturn ObserveEditorLocalReferenceReturn(
    const syntax::ValueStmt& statement,
    EditorReferenceOwnerLocator locate_owner,
    const void* context)
{
    EditorLocalReferenceReturn observation;
    if (statement.kind != syntax::StmtKind::Return || !statement.value ||
        !statement.value->facts || !statement.value->facts->conversion)
        return observation;

    const auto& conversion = *statement.value->facts->conversion;
    if (conversion.form != ConversionForm::Reference || conversion.temporary ||
        !conversion.target)
        return observation;

    EditorReferenceResultKind result;
    switch (conversion.target->kind)
    {
    case TypeKind::LValueReference:
        result = EditorReferenceResultKind::LValueReference;
        break;
    case TypeKind::RValueReference:
        result = EditorReferenceResultKind::RValueReference;
        break;
    default:
        return observation;
    }

    const Entity* origin = ClassifyEditorDanglingReturn(statement);
    if (!origin)
        return observation;

    observation.result = result;
    observation.result_type = conversion.target;
    observation.origin = origin;
    observation.owner = origin->owner;
    if (locate_owner && observation.owner)
    {
        const auto location = locate_owner(*observation.owner, context);
        if (location.known)
            observation.owner_location = location;
    }
    return observation;
}

} // namespace sema

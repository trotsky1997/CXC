#include "sema/editor_exception_facts.h"

#include "sema/semantic_graph.h"
#include "sema/semantic_types.h"

namespace sema {

EditorExceptionFacts GetEditorExceptionFacts(const FunctionEntity& function,
                                            EditorExceptionSpan specification)
{
    EditorExceptionFacts facts;
    if (specification.present && specification.begin < specification.end)
        facts.specification = specification;

    const Type* type = function.type;
    if (type == nullptr || type->kind != TypeKind::Function)
        return facts;

    const Type* spec = type->owner;
    if (spec == nullptr || spec->kind != TypeKind::Value ||
        spec->element == nullptr || spec->element->kind != TypeKind::Fundamental ||
        spec->bound > 1)
        return facts;

    facts.noexcept_value = type->is_nothrow_function()
        ? EditorNoexcept::NonThrowing
        : EditorNoexcept::PotentiallyThrowing;
    return facts;
}

} // namespace sema

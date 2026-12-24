#include "sema/editor_exception_facts.h"

#include "sema/semantic_graph.h"
#include "sema/semantic_types.h"

namespace sema {

bool EditorExceptionFactsUnitTest()
{
    Type boolean{};
    boolean.kind = TypeKind::Fundamental;
    boolean.fundamental = FundamentalType::Bool;

    Type value{};
    value.kind = TypeKind::Value;
    value.element = &boolean;

    Type type{};
    type.kind = TypeKind::Function;
    type.owner = &value;

    FunctionEntity function{};
    function.type = &type;

    EditorExceptionSpan span{12, 20, true};
    value.bound = 1;
    EditorExceptionFacts facts = GetEditorExceptionFacts(function, span);
    if (facts.noexcept_value != EditorNoexcept::NonThrowing ||
        !facts.specification.present || facts.specification.begin != 12 ||
        facts.specification.end != 20)
        return false;

    value.bound = 0;
    if (GetEditorExceptionFacts(function).noexcept_value != EditorNoexcept::PotentiallyThrowing)
        return false;

    type.owner = nullptr;
    facts = GetEditorExceptionFacts(function, span);
    if (facts.noexcept_value != EditorNoexcept::Unknown || !facts.specification.present)
        return false;

    Type dependent{};
    dependent.kind = TypeKind::TemplateParameter;
    type.owner = &dependent;
    if (GetEditorExceptionFacts(function).noexcept_value != EditorNoexcept::Unknown)
        return false;

    type.owner = &value;
    value.bound = 1;
    type.kind = TypeKind::Pointer;
    facts = GetEditorExceptionFacts(function, EditorExceptionSpan{20, 12, true});
    if (facts.noexcept_value != EditorNoexcept::Unknown || facts.specification.present)
        return false;

    function.type = nullptr;
    return GetEditorExceptionFacts(function).noexcept_value == EditorNoexcept::Unknown;
}

} // namespace sema

#include "sema/editor_call_context.h"
#include "sema/expression_facts.h"
#include "sema/function_records.h"
#include "types/fundamental_type.h"

namespace sema {
bool EditorCallContextFactsUnitTest() {
    Type integer{}; integer.kind = TypeKind::Fundamental; integer.fundamental = FundamentalType::Int;
    const Type* parameters[] = {&integer};
    Type signature{}; signature.kind = TypeKind::Function; signature.element = &integer;
    signature.param_count = 1; signature.params = parameters; signature.variadic = true;
    FunctionEntity function{}; function.kind = EntityKind::Function; function.type = &signature;
    ExprFacts facts{}; facts.entity = &function; facts.flags = kDirectCall;
    EditorTypeTable types;
    const auto context = DescribeEditorCall(facts, types);
    if (!context.available || !context.arity_known || !context.variadic || !context.return_type ||
        context.parameters.size() != 1 || context.parameters[0].type != context.return_type) return false;
    facts.flags = 0;
    return !DescribeEditorCall(facts, types).available;
}
}

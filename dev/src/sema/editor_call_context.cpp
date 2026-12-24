#include "sema/editor_call_context.h"
#include "sema/expression_facts.h"
#include "sema/function_records.h"
#include "syntax/ast_types.h"
#include "lex/identifier_table.h"
#include <utility>

namespace sema {
EditorCallContextFact DescribeEditorCall(const ExprFacts& facts, EditorTypeTable& types) {
    EditorCallContextFact result;
    if (!(facts.flags & kDirectCall) || !facts.entity || facts.entity->kind != EntityKind::Function) return result;
    const auto* function = static_cast<const FunctionEntity*>(facts.entity);
    const auto* type = function->type;
    if (!type || type->kind != TypeKind::Function) return result;
    result.available = true;
    result.return_type = types.intern(type->element);
    result.arity_known = !type->c_unprototyped();
    result.variadic = type->variadic;
    if (!result.arity_known || (type->param_count && !type->params)) return result;
    const auto* clause = function->parameters;
    const bool named = clause && clause->parameters.size == type->param_count;
    for (uint32_t position = 0; position < type->param_count; ++position) {
        EditorCallParameter parameter;
        parameter.position = position;
        parameter.type = types.intern(type->params[position]);
        if (named) {
            const auto* declaration = clause->parameters[position];
            const auto* name = declaration ? syntax::NameOfDeclarator(declaration->declarator) : nullptr;
            if (name && name->components.size == 1 &&
                name->last().kind == syntax::NameComponentKind::Identifier && name->last().identifier) {
                const auto* identifier = name->last().identifier;
                parameter.name.assign(identifier->spelling, identifier->length);
            }
        }
        result.parameters.push_back(std::move(parameter));
    }
    return result;
}
}

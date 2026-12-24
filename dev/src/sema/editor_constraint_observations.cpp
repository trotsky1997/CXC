#include "sema/editor_constraint_observations.h"
#include "sema/function_records.h"

#include <limits>

namespace sema {
namespace {

const TemplateHead* HeadFor(const Entity* entity, const TemplateHead* function_template_head)
{
    if (entity == nullptr)
        return nullptr;

    if (entity->kind == EntityKind::Class)
    {
        const ClassEntity* klass = static_cast<const ClassEntity*>(entity);
        if (klass->templ != nullptr)
            return klass->templ->head;
        return nullptr;
    }

    if (entity->kind == EntityKind::Function) {
        if (function_template_head) return function_template_head;
        const auto* function = static_cast<const FunctionEntity*>(entity);
        if (const auto* head = HeadOf(function)) return head;
        return function->primary ? HeadOf(function->primary) : nullptr;
    }
    if (entity->kind == EntityKind::Concept || entity->kind == EntityKind::ConstraintPredicate)
        return static_cast<const ConstraintPredicate*>(entity)->head;

    return nullptr;
}

} // namespace

EditorConstraintObservations SummarizeEditorConstraintObservations(
    const Entity* entity, const TemplateHead* function_template_head)
{
    EditorConstraintObservations result;
    result.entity = entity;
    if (entity && (entity->kind == EntityKind::Concept || entity->kind == EntityKind::ConstraintPredicate)) {
        const auto* predicate = static_cast<const ConstraintPredicate*>(entity);
        result.predicate_known = true;
        result.has_definition = predicate->definition != nullptr;
        result.has_trailing = predicate->trailing != nullptr;
        result.type_constraint_count = predicate->type_constraint_count;
        result.normalization_state = static_cast<uint8_t>(predicate->normalization_state);
    }
    const TemplateHead* head = HeadFor(entity, function_template_head);
    if (head == nullptr)
        return result;

    result.template_head_known = true;
    result.parameter_count = head->count;
    if (head->count == 0 || head->parameters == nullptr)
        return result;

    result.parameters.reserve(head->count);
    for (uint32_t i = 0; i < head->count; ++i)
    {
        const TemplateParameterEntity* parameter = head->parameters[i];
        if (parameter == nullptr)
            continue;
        EditorConstraintReference row;
        row.id = static_cast<uint32_t>(result.parameters.size()) + 1;
        row.parameter_id = row.id;
        row.depth = parameter->depth;
        row.index = parameter->index;
        row.non_type = parameter->non_type;
        row.pack = parameter->pack;
        row.template_template = parameter->template_template;
        row.has_value_type = parameter->value_type != nullptr;
        result.parameters.push_back(row);
    }
    return result;
}

} // namespace sema

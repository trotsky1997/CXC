#include "sema/editor_constraint_observations.h"
#include "sema/function_records.h"
#include "sema/semantic_types.h"

namespace sema {
namespace {

bool Same(const EditorConstraintReference& a, const EditorConstraintReference& b)
{
    return a.id == b.id && a.parameter_id == b.parameter_id && a.depth == b.depth &&
        a.index == b.index && a.non_type == b.non_type && a.pack == b.pack &&
        a.template_template == b.template_template && a.has_value_type == b.has_value_type;
}

} // namespace

bool EditorConstraintObservationsUnitTest()
{
    if (SummarizeEditorConstraintObservations(nullptr).template_head_known)
        return false;

    ClassEntity klass{};
    klass.kind = EntityKind::Class;
    ClassTemplateFacts facts{};
    TemplateParameterEntity first{};
    TemplateParameterEntity second{};
    TemplateParameterEntity* parameters[] = {&first, &second};
    first.depth = 1;
    first.index = 0;
    first.non_type = false;
    first.pack = false;
    second.depth = 1;
    second.index = 1;
    second.non_type = true;
    second.pack = true;
    Type value_type{}; second.value_type = &value_type;
    TemplateHead head{};
    head.count = 2;
    head.parameters = parameters;
    facts.head = &head;
    klass.templ = &facts;

    const EditorConstraintObservations observed = SummarizeEditorConstraintObservations(&klass);
    if (!observed.template_head_known || observed.parameter_count != 2 || observed.parameters.size() != 2)
        return false;
    if (observed.parameters[0].id != 1 || observed.parameters[0].index != 0 ||
        observed.parameters[0].non_type || observed.parameters[0].has_value_type)
        return false;
    if (observed.parameters[1].id != 2 || observed.parameters[1].index != 1 ||
        !observed.parameters[1].non_type || !observed.parameters[1].pack ||
        !observed.parameters[1].has_value_type)
        return false;

    const EditorConstraintObservations repeated = SummarizeEditorConstraintObservations(&klass);
    if (repeated.parameters.size() != observed.parameters.size())
        return false;
    for (std::size_t i = 0; i < observed.parameters.size(); ++i)
        if (!Same(observed.parameters[i], repeated.parameters[i]))
            return false;

    FunctionEntity function{};
    function.kind = EntityKind::Function;
    if (SummarizeEditorConstraintObservations(&function).template_head_known)
        return false;
    const EditorConstraintObservations function_observed = SummarizeEditorConstraintObservations(&function, &head);
    if (!function_observed.template_head_known || function_observed.parameter_count != 2 ||
        function_observed.parameters.size() != 2) return false;
    ConceptEntity concept_entity{}; concept_entity.kind = EntityKind::Concept; concept_entity.head=&head; concept_entity.type_constraint_count=1;
    const auto predicate=SummarizeEditorConstraintObservations(&concept_entity);
    return predicate.template_head_known && predicate.predicate_known && predicate.type_constraint_count==1;
}

} // namespace sema

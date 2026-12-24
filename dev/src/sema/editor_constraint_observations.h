#pragma once

#include <cstdint>
#include <vector>

#include "sema/template_records.h"

namespace sema {

// A report-local reference. IDs are assigned in observation order and are
// stable for the lifetime of one summary; they are not semantic graph IDs.
// Zero means that the referenced fact was unavailable.
struct EditorConstraintReference
{
    uint32_t id = 0;
    uint32_t parameter_id = 0;
    uint16_t depth = 0;
    uint16_t index = 0;
    bool non_type = false;
    bool pack = false;
    bool template_template = false;
    bool has_value_type = false;
};

// This view only records facts present in CXC's semantic records. It does not
// evaluate a constraint or infer whether a template can be instantiated.
struct EditorConstraintObservations
{
    const Entity* entity = nullptr; // borrowed semantic graph entity
    bool template_head_known = false;
    uint32_t parameter_count = 0;
    std::vector<EditorConstraintReference> parameters;
    bool predicate_known = false, has_definition = false, has_trailing = false;
    uint32_t type_constraint_count = 0;
    uint8_t normalization_state = 0;
};

// Owns its observation rows. The entity and each Type in the semantic graph
// remain borrowed. For a class template, its current ClassTemplateFacts::head
// is collected. For other entities, callers may supply the actual head from
// their FunctionTemplateFacts; a null head is represented explicitly as
// unknown rather than as an empty parameter list.
EditorConstraintObservations SummarizeEditorConstraintObservations(
    const Entity* entity, const TemplateHead* function_template_head = nullptr);

bool EditorConstraintObservationsUnitTest();

} // namespace sema

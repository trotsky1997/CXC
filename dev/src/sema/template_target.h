// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sema/template_records.h"

namespace sema {
// P2841: the two non-type-template families are still template names,
// distinct from a type template and from a specialization's value.
inline TemplateTarget ParameterTarget(const TemplateParameterEntity* p)
{
    return p && p->template_template && p->template_head ? p->template_head->target : TemplateTarget::Type;
}
inline TemplateTarget ArgumentTarget(const Type* type)
{
    if(type && type->entity) {
        if(type->kind==TypeKind::Template) {
            if(type->entity->kind==EntityKind::Concept)return TemplateTarget::Concept;
            if(type->entity->kind==EntityKind::Variable)return TemplateTarget::Variable;
        } else if(type->kind==TypeKind::TemplateTemplateParameter || type->kind==TypeKind::BoundPack)
            return ParameterTarget(static_cast<const TemplateParameterEntity*>(type->entity));
    }
    return TemplateTarget::Type;
}
inline const TemplateHead* TargetHead(const Binding* binding, TemplateTarget target)
{
    if(!binding || !binding->entity || binding->entity->kind!=EntityKind::TemplateParameter)return nullptr;
    const auto* param=static_cast<const TemplateParameterEntity*>(binding->entity);
    return ParameterTarget(param)==target?param->template_head:nullptr;
}
inline const TemplateHead* ParameterConcept(const Binding* binding)
{
    return TargetHead(binding, TemplateTarget::Concept);
}
}

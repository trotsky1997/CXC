// SPDX-License-Identifier: Apache-2.0
// Shared class-identity preconditions for bounded, empty type computations.
// Callers must separately check every written member, argument and base.
    const ClassEntity* shape_skeleton(const TemplateDecl& t,const Scope* owner,const ClassSpecifier* w,
                                      bool false_base=false) {
        if(!w||TemplateConstraint(t)||w->key!=TokenKind::KW_STRUCT||w->final||w->attributes||w->pack||
           !w->name||w->name->global||w->name->dependent_qualifier||w->name->components.size!=1||
           w->name->last().kind!=NameComponentKind::Identifier||w->name->last().template_keyword||
           !step(t.location))return nullptr;
        const bool partial=w->name->last().has_arguments;
        const auto* cls=selector_definition(w,t.location);
        const auto* f=cls?cls->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        const auto* concrete=false_base?same_type_base(cls,false):nullptr;
        if(!cls||!f||!h||cls->owner!=owner||!cls->scope||cls->scope->entity!=cls||cls->scope->directives||
           !f->definition_parameters||f->definition_parameters->kind!=ScopeKind::TemplateParameters||
           cls->scope->parent!=f->definition_parameters||f->definition_parameters->parent!=owner||
           f->role!=(partial?TemplateRole::Partial:TemplateRole::Template)||f->definition!=w||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !cls->name||cls->name!=w->name->last().identifier||!cls->type||ClassOf(cls->type)!=cls||
           !checked_type(cls->type)||!cls->complete||!cls->empty||cls->anonymous||cls->dynamic||cls->polymorphic||
           cls->members||cls->member_count||cls->user_declared_constructor||
           (false_base?!concrete:(cls->bases||cls->base_count))||
           cls->has_conversion_functions!=(concrete&&concrete->has_conversion_functions)||
           cls->dependent_bases!=(w->has_base_clause&&!false_base)||cls->inherits_constructors||
           cls->members_initialized||cls->pack||cls->packed||cls->may_alias||cls->alignment_request||
           !h->parameters||h->count!=t.parameters->parameters.size||!NativeStrictTemplateAudit::unconstrained(analyzer_,h))
            return nullptr;
        const auto* e=graph_.names.find(owner,cls->name);
        const auto* tag=e?e->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||tag->entity!=(partial?f->pattern:cls)||tag->declared_in!=owner||
           tag->introduced_by_using||tag->name!=cls->name)return nullptr;
        for(uint32_t i=0;i<h->count;++i)
            if(!t.parameters->parameters[i]||!h->parameters[i]||h->parameters[i]->owner!=f->definition_parameters||
               (h->defaults&&h->defaults[i])||(h->default_values&&h->default_values[i]))return nullptr;
        return cls;
    }
    static const Expr* shape_assertion(const Decl* d) {
        if(!d||d->kind!=DeclKind::StaticAssert)return nullptr;
        const auto& a=static_cast<const StaticAssertDecl&>(*d);
        return !a.user_defined_message&&!a.independent_condition&&!a.condition_checked?a.condition:nullptr;
    }

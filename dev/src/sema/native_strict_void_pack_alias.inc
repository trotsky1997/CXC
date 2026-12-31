// Exact declaration-only void_t shape. The real alias substitution engine
// must still substitute each dependent discarded argument (CWG1558).
// No generic variadic declaration, runtime object, pack expansion or body rule.
    bool type_only_void_pack_alias(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||list->parameters.size!=1||TemplateConstraint(t)||!d||d->kind!=DeclKind::Alias)return false;
        const auto* wp=list->parameters[0];const auto& alias=static_cast<const AliasDecl&>(*d);
        if(!wp||wp->kind!=TemplateParameterKind::Type||wp->name||!wp->pack||wp->default_type||wp->default_value||
           alias.attributes||!alias.name||!alias.type||!step(t.location))return false;
        const auto* at=alias.type;const auto* x=at->declarator;
        if(at->specifiers.size!=1||at->specifiers[0].kind!=DeclSpecKind::Keyword||at->specifiers[0].keyword!=TokenKind::KW_VOID||
           (x&&(!x->abstract||x->name||x->nested||!x->pointers.empty()||!x->suffixes.empty()||x->attributes||
                x->pack!=PackPosition::None||x->c_prototype_star||x->c_nested_type_attributes)))return false;
        const auto* b=alias.declared;
        if(!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||b->entity->kind!=EntityKind::AliasTemplate||
           b->name!=alias.name||!b->declared_in||b->declared_in->kind!=ScopeKind::Namespace||
           b->entity->owner!=b->declared_in||!same_type(b->type,b->entity->type)||
           !b->type||b->type->kind!=TypeKind::Fundamental||b->type->cv||!IsVoid(b->type))return false;
        const auto* ae=static_cast<const AliasTemplateEntity*>(b->entity);const auto* h=ae->head;
        const auto* entry=graph_.names.find(b->declared_in,alias.name);
        // The semantic producer marks the unused argument bit and retains
        // a dependent alias-id stand-in when composition needs it. Never
        // treat the discarded argument as an unconditional successful use.
        if(!entry||entry->type!=b||!h||h->count!=1||h->trailing_pack!=0||!h->parameters||ae->discarded!=1||
           (h->defaults&&h->defaults[0])||(h->default_values&&h->default_values[0]))return false;
        const auto* p=h->parameters[0];const auto* canonical=p?p->canonical:nullptr;
        if(!p||p->name||p->non_type||!p->pack||p->template_template||p->index!=0||p->value_type||
           !p->type||p->type->kind!=TypeKind::TemplateParameter||p->type->cv||!p->owner||
           p->owner->kind!=ScopeKind::TemplateParameters||p->owner->parent!=b->declared_in||
           !canonical||canonical->canonical!=canonical||canonical->name||canonical->non_type||!canonical->pack||
           canonical->template_template||canonical->depth!=p->depth||canonical->index!=p->index||
           !same_type(p->type,canonical->type))return false;
        if(const auto* stand=ae->stand_in) {
            const auto* facts=stand->templ;
            if(!facts||facts->role!=TemplateRole::Template||!facts->alias_stand_in||facts->definition||facts->head||
               facts->explicit_specialization||facts->explicit_instantiation||facts->extern_instantiation||
               stand->owner!=b->declared_in||stand->name!=b->name||stand->complete||stand->scope||stand->members||
               stand->member_count||stand->bases||stand->base_count||stand->dynamic||stand->polymorphic||
               !stand->type||stand->type->kind!=TypeKind::Class||stand->type->entity!=stand||!checked_type(stand->type)||
               (entry->tag&&entry->tag->entity==stand))return false;
        }
        checked_void_packs_.insert(ae);
        ++out_.type_only_void_pack_alias_checks;return true;
    }

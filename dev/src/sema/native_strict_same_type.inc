// Exact two-type same-trait: declaration-only inheritance from the
// previously verified bool constant pattern, no object/inheritance ABI.
    struct SameTypePattern { const ClassEntity* partial=nullptr; };
    std::unordered_map<const ClassEntity*,SameTypePattern> same_type_patterns_;
    // The base must be the actual selected integral_constant<bool,V>
    // instance, not a class with a coincidentally shaped member.
    const ClassEntity* same_type_base(const ClassEntity* cls,bool expected,bool dependent_origin=false) {
        const auto* base=cls?cls->bases:nullptr;
        if(!cls||cls->base_count!=1||!base||base->next||base->is_virtual||base->dependent!=dependent_origin||
           base->access!=Access::Public||!base->base||base->base->kind!=EntityKind::Class)return nullptr;
        const auto* b=static_cast<const ClassEntity*>(base->base);
        const auto* f=b->templ;
        if(!b->type||b->type->kind!=TypeKind::Class||b->type->entity!=b||!checked_type(b->type)||
           !b->complete||!b->empty||b->members||b->member_count||b->bases||b->base_count||
           b->dynamic||b->polymorphic||!f||f->role!=TemplateRole::Specialization||
           f->dependent||f->partial||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           !f->pattern||!inert_value_patterns_.contains(f->pattern)||f->argument_count!=2||!f->arguments)return nullptr;
        const auto* bt=f->arguments[0];const auto* bv=f->arguments[1];
        if(!bt||bt->kind!=TypeKind::Fundamental||bt->fundamental!=FundamentalType::Bool||bt->cv||!checked_type(bt)||
           !bv||bv->kind!=TypeKind::Value||bv->entity||bv->bound!=uint64_t(expected)||
           !same_type(bv->element,bt)||!checked_type(bv))return nullptr;
        return b;
    }
    bool type_only_same_pattern(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class||
           (list->parameters.size!=1&&list->parameters.size!=2))return false;
        const auto count=list->parameters.size;
        for(const auto* p:list->parameters)if(!p||p->kind!=TemplateParameterKind::Type||!step(t.location))return false;
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* w=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||!w->has_base_clause||w->bases.size!=1||
           w->attributes||w->pack||!w->members.empty()||!w->name||w->name->global||w->name->dependent_qualifier||
           w->name->components.size!=1||w->name->last().kind!=NameComponentKind::Identifier||
           w->name->last().template_keyword)return false;
        const auto& written_base=w->bases[0];const auto* bn=written_base.name;
        if(written_base.is_virtual||written_base.virtual_first||written_base.pack||written_base.dependent||
           (written_base.has_access&&written_base.access!=TokenKind::KW_PUBLIC)||
           !plain_name(bn)||bn->global||bn->components.size!=1)return false;
        const bool partial=w->name->last().has_arguments;
        if((partial&&(count!=1||w->name->last().arguments.size!=2))||(!partial&&count!=2))return false;
        const auto* cls=selector_definition(w,t.location);const auto* f=cls?cls->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        if(!cls||!f||!h||f->definition!=w||(partial?f->role!=TemplateRole::Partial:f->role!=TemplateRole::Template)||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||!cls->scope||cls->scope->entity!=cls||
           !f->definition_parameters||cls->scope->parent!=f->definition_parameters||
           cls->name!=w->name->last().identifier||!cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||
           !checked_type(cls->type)||!cls->complete||!cls->empty||cls->anonymous||cls->dynamic||cls->polymorphic||
           cls->members||cls->member_count||cls->user_declared_constructor||cls->dependent_bases||cls->inherits_constructors||
           cls->members_initialized||cls->pack||cls->packed||cls->may_alias||cls->alignment_request||
           h->count!=count||h->trailing_pack!=count||!h->parameters)return false;
        for(uint32_t i=0;i<count;++i)
            if(!selector_type_head(list->parameters[i],h->parameters[i],f->definition_parameters,i,false,
                h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr))return false;
        if(count==2&&(h->parameters[0]->canonical==h->parameters[1]->canonical||
                      h->parameters[0]->name==h->parameters[1]->name))return false;
        const auto* base=same_type_base(cls,partial);if(!base)return false;
        const auto* be=graph_.names.find(cls->owner,bn->last().identifier);const auto* bb=be?be->type:nullptr;
        if(!bb||bb->kind!=BindingKind::TypeAlias||bb->aligned_alias||!bb->entity||bb->entity->kind!=EntityKind::Typedef||
           bb->declared_in!=cls->owner||bb->entity->owner!=cls->owner||!same_type(bb->type,base->type)||
           !same_type(bb->type,bb->entity->type))return false;
        const auto* entry=graph_.names.find(cls->owner,cls->name);const auto* tag=entry?entry->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||tag->declared_in!=cls->owner||tag->name!=cls->name)return false;
        if(partial) {
            const auto* primary=f->pattern;auto it=same_type_patterns_.find(primary);
            if(!primary||tag->entity!=primary||it==same_type_patterns_.end()||it->second.partial||
               f->argument_count!=2||!f->arguments)return false;
            for(uint32_t i=0;i<2;++i)
                if(!selector_written_type_arg(w->name->last().arguments[i],list->parameters[0]->name)||
                   !same_type(f->arguments[i],h->parameters[0]->type))return false;
            it->second.partial=cls;
        }else if(tag->entity!=cls||!same_type_patterns_.emplace(cls,SameTypePattern{}).second)return false;
        if(!type_only_patterns_.insert(cls).second)return false;
        if(partial)++out_.same_type_partial_checks;else ++out_.same_type_primary_checks;
        return true;
    }
    bool same_type_query_operand(const Type* t) {
        if(!t||t->dependence==2||!checked_type(t))return false;
        // Type identity only: cv/ref are not erased. No pointer/member
        // pointer or general class layout is admitted by this predicate.
        if(t->kind==TypeKind::LValueReference||t->kind==TypeKind::RValueReference)t=t->element;
        if(!t||t->dependence==2||!checked_type(t))return false;
        if(t->kind==TypeKind::Fundamental)return true;
        const auto* cls=t->kind==TypeKind::Class&&t->entity&&t->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(t->entity):nullptr;
        return cls&&class_shapes_.contains(cls)&&same_type(t->unqualified,cls->type);
    }
    bool checked_inherited_predicate_value(const ClassEntity* cls,const ClassEntity* base,bool equal) {
        if(!base||!base->scope)return false;
        // The inherited member is the actual instantiated static data
        // member of the selected integral_constant base. Its pattern
        // identity and actual typed constant must match the chosen bool.
        const auto* primary=base->templ->pattern;const auto* pf=primary?primary->templ:nullptr;
        const auto* wd=pf?pf->definition:nullptr;
        if(!wd||wd->members.size!=5||!wd->members[0]||wd->members[0]->kind!=DeclKind::Simple||
           !primary->scope)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*wd->members[0]);
        if(decl.declarators.size!=1)return false;
        const auto* pb=decl.declarators[0].declared;
        const auto* pattern=pb&&pb->entity&&pb->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(pb->entity):nullptr;
        if(!pattern||pattern->owner!=primary->scope||!pattern->name)return false;
        const auto* e=graph_.names.find(base->scope,pattern->name);const auto* b=e?e->value:nullptr;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        if(!v||b->declared_in!=base->scope||v->owner!=base->scope||v->name!=pattern->name||
           !v->templ||v->templ->pattern!=pattern||!v->is_static||!v->is_constexpr||v->member||
           v->is_thread_local||v->is_extern||!v->type||v->type->cv!=kConst||
           !same_type(v->type->unqualified,base->templ->arguments[0])||!same_type(v->type,b->type)||
           v->constant!=ConstantState::Value||!same_type(v->value.type,base->templ->arguments[0])||
           v->value.bits!=uint64_t(equal))return false;
        // No own shadow definition may substitute for inherited value.
        if(graph_.names.find(cls->scope,pattern->name))return false;
        return true;
    }
    bool type_only_same_concrete_alias(const Binding* binding) {
        const auto* ty=binding?binding->type:nullptr;
        const auto* cls=ty&&ty->kind==TypeKind::Class&&!ty->cv&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           f->argument_count!=2||!f->arguments||!binding->declared_in||binding->declared_in->kind!=ScopeKind::Namespace||
           !binding->entity||binding->entity->owner!=binding->declared_in||!same_type(ty,cls->type))return false;
        const auto it=same_type_patterns_.find(f->pattern);
        if(it==same_type_patterns_.end()||!it->second.partial||
           !same_type_query_operand(f->arguments[0])||!same_type_query_operand(f->arguments[1])||
           !cls->complete||!cls->empty||cls->members||cls->member_count||cls->dynamic||cls->polymorphic)return false;
        const bool equal=f->arguments[0]->canonical==f->arguments[1]->canonical;
        if(equal?f->partial!=it->second.partial:f->partial!=nullptr)return false;
        if(!checked_inherited_predicate_value(cls,same_type_base(cls,equal),equal))return false;
        ++out_.same_type_concrete_checks;++out_.same_type_value_checks;
        return true;
    }

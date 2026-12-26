// Exact type-only pointer predicate delegates to an already checked Cv
// transformation and direct unary pointer implementation. No runtime
// pointer/derived-class admission follows.
    struct PointerDelegate {const ClassEntity* impl;const ClassEntity* cv;};
    std::unordered_map<const ClassEntity*,PointerDelegate> pointer_delegates_;
    bool type_only_pointer_delegate(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class||list->parameters.size!=1)return false;
        const auto* wp=list->parameters[0];
        if(!wp||wp->kind!=TemplateParameterKind::Type||!step(t.location))return false;
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* w=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||!w->has_base_clause||w->bases.size!=1||
           w->attributes||w->pack||!w->members.empty()||!plain_name(w->name)||w->name->global||w->name->components.size!=1)return false;
        const auto& wb=w->bases[0];const auto* n=wb.name;
        if(wb.is_virtual||wb.virtual_first||wb.pack||!wb.dependent||(wb.has_access&&wb.access!=TokenKind::KW_PUBLIC)||
           !n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=2)return false;
        const auto& ns=n->components[0];const auto& last=n->components[1];
        if(ns.kind!=NameComponentKind::Identifier||ns.template_keyword||ns.has_arguments||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||!last.has_arguments||last.arguments.size!=1)return false;
        const auto& arg=last.arguments[0];
        if(arg.pack||arg.expression||!arg.type)return false;
        const auto* cn=transform_name(arg.type);
        const auto* cls=selector_definition(w,t.location);const auto* f=cls?cls->templ:nullptr;const auto* h=f?f->head:nullptr;
        // The analyzer deliberately has no materialized base in this
        // dependent declaration. Exact concrete selected base is proved
        // separately, not fabricated at the pattern.
        if(!cls||!f||!h||f->definition!=w||f->role!=TemplateRole::Template||f->partials||f->partial_positions||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||!cls->scope||cls->scope->entity!=cls||
           !f->definition_parameters||cls->scope->parent!=f->definition_parameters||
           cls->name!=w->name->last().identifier||!cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||
           !checked_type(cls->type)||!cls->complete||!cls->empty||cls->anonymous||cls->dynamic||cls->polymorphic||
           cls->members||cls->member_count||cls->bases||cls->base_count||!cls->dependent_bases||
           cls->user_declared_constructor||cls->inherits_constructors||cls->members_initialized||
           cls->pack||cls->packed||cls->may_alias||cls->alignment_request||
           h->count!=1||h->trailing_pack!=1||!h->parameters||
           !selector_type_head(wp,h->parameters[0],f->definition_parameters,0,false,
              h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr))return false;
        const auto* ce=graph_.names.find(cls->owner,cls->name);
        if(!ce||!ce->tag||!IsClassTemplate(ce->tag)||ce->tag->entity!=cls||ce->tag->declared_in!=cls->owner)return false;
        // Actual ordinary nested namespace binding, not textual detail-name
        // recognition and not an arbitrary imported or alias namespace.
        const auto* ne=graph_.names.find(cls->owner,ns.identifier);const auto* nb=ne?ne->type:nullptr;
        const auto* entity=nb&&nb->kind==BindingKind::Namespace&&nb->entity&&nb->entity->kind==EntityKind::Namespace?
            static_cast<const NamespaceEntity*>(nb->entity):nullptr;
        if(!entity||entity->owner!=cls->owner||entity->is_inline||!entity->scope||
           entity->scope->parent!=cls->owner||entity->scope->entity!=entity||nb->declared_in!=cls->owner)return false;
        const auto* ie=graph_.names.find(entity->scope,last.identifier);const auto* tag=ie?ie->tag:nullptr;
        const auto* impl=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        if(!impl||impl->owner!=entity->scope||tag->declared_in!=entity->scope||impl->name!=last.identifier)return false;
        const auto pi=unary_predicates_.find(impl);
        if(pi==unary_predicates_.end()||pi->second.kind!=UnaryPredicateKind::Pointer||!pi->second.partial||
           pi->second.alias_scope!=cls->owner)return false;
        const auto* cv=transform_named_alias(cn,cls->owner);
        const auto ci=cv_compositions_.find(cv);
        if(ci==cv_compositions_.end()||ci->second.ref_first||
           !selector_written_type_arg(cn->last().arguments[0],wp->name))return false;
        if(!pointer_delegates_.emplace(cls,PointerDelegate{impl,cv}).second||
           !type_only_patterns_.insert(cls).second)return false;
        ++out_.pointer_delegate_pattern_checks;return true;
    }
    bool checked_pointer_delegate_instance(const ClassEntity* cls,const Type*& normalized,const ClassEntity*& bool_base) {
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->argument_count!=1||!f->arguments||
           !cls->complete||!cls->empty||cls->members||cls->member_count||cls->dynamic||cls->polymorphic||!cls->scope)return false;
        const auto it=pointer_delegates_.find(f->pattern);
        if(it==pointer_delegates_.end()||!cv_query_operand(f->arguments[0]))return false;
        const auto* arg=f->arguments[0];normalized=arg;
        if(arg->kind!=TypeKind::LValueReference&&arg->kind!=TypeKind::RValueReference)normalized=arg->unqualified;
        if(!normalized||!checked_type(normalized))return false;
        // Independent read-only actual existing Cv specialization and
        // its selected instantiated member. No new cache request/demand.
        const auto* cv=analyzer_.existing_unary_class_specialization(it->second.cv,arg);
        const auto* cf=cv?cv->templ:nullptr;const auto ci=cv_compositions_.find(it->second.cv);
        if(ci==cv_compositions_.end()||ci->second.ref_first||!cf||cf->role!=TemplateRole::Specialization||cf->dependent||
           cf->partial||cf->explicit_specialization||cf->explicit_instantiation||cf->extern_instantiation||cf->alias_stand_in||
           cf->pattern!=it->second.cv||cf->argument_count!=1||!cf->arguments||!same_type(cf->arguments[0],arg)||
           !cv->complete||!cv->empty||cv->members||cv->member_count||cv->bases||cv->base_count||
           !cv->scope||cv->dynamic||cv->polymorphic)return false;
        const auto* me=graph_.names.find(cv->scope,ci->second.member);const auto* mb=me?me->type:nullptr;
        if(!mb||mb->kind!=BindingKind::TypeAlias||mb->aligned_alias||!mb->entity||mb->entity->kind!=EntityKind::Typedef||
           mb->entity->owner!=cv->scope||mb->declared_in!=cv->scope||
           !same_type(mb->type,mb->entity->type)||!same_type(mb->type,normalized))return false;
        // Actual concrete direct dependent-origin implementation base,
        // same canonical normalized argument and existing cache identity.
        const auto* base=cls->bases;
        if(cls->base_count!=1||!base||base->next||base->is_virtual||!base->dependent||base->access!=Access::Public||
           !base->base||base->base->kind!=EntityKind::Class)return false;
        const auto* impl=static_cast<const ClassEntity*>(base->base);
        const auto* df=impl->templ;const auto pi=unary_predicates_.find(it->second.impl);
        const bool value=normalized->kind==TypeKind::Pointer&&!normalized->cv;
        if(pi==unary_predicates_.end()||pi->second.kind!=UnaryPredicateKind::Pointer||!pi->second.partial||
           impl!=analyzer_.existing_unary_class_specialization(it->second.impl,normalized)||
           !df||df->role!=TemplateRole::Specialization||df->dependent||
           df->explicit_specialization||df->explicit_instantiation||df->extern_instantiation||df->alias_stand_in||
           df->pattern!=it->second.impl||df->argument_count!=1||!df->arguments||!same_type(df->arguments[0],normalized)||
           (value?df->partial!=pi->second.partial:df->partial!=nullptr)||
           !impl->complete||!impl->empty||impl->members||impl->member_count||impl->dynamic||impl->polymorphic)return false;
        bool_base=same_type_base(impl,value);
        // Both no-shadow checks, same actual inherited typed member of
        // that one actual selected Bool base. No arbitrary base traversal.
        if(!checked_inherited_predicate_value(impl,bool_base,value)||
           !checked_inherited_predicate_value(cls,bool_base,value))return false;
        return true;
    }

    bool type_only_pointer_delegate_concrete_alias(const Binding* binding) {
        const auto* ty=binding?binding->type:nullptr;
        const auto* cls=ty&&ty->kind==TypeKind::Class&&!ty->cv&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        if(!cls||!binding->declared_in||binding->declared_in->kind!=ScopeKind::Namespace||!binding->entity||
           binding->entity->owner!=binding->declared_in||!same_type(ty,cls->type))return false;
        const Type* normalized=nullptr;const ClassEntity* base=nullptr;
        if(!checked_pointer_delegate_instance(cls,normalized,base))return false;
        ++out_.pointer_delegate_concrete_checks;++out_.pointer_delegate_cv_checks;
        ++out_.pointer_delegate_impl_checks;++out_.pointer_delegate_value_checks;return true;
    }

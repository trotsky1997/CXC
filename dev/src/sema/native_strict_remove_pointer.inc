// Exact type-only remove_pointer composition. No pointer runtime admission.
    struct RemovePointerPattern {const Identifier* member;const ClassEntity* selector;const ClassEntity* predicate;const ClassEntity* impl;const ClassEntity* cv;};
    std::unordered_map<const ClassEntity*,RemovePointerPattern> remove_pointer_patterns_;
    std::unordered_map<const Binding*,CvConcrete> remove_pointer_concrete_aliases_;
    const ClassEntity* qualified_pointer_transform(const Name* n,const Scope* scope) {
        if(!n||n->global||!n->typename_keyword||n->components.size!=3)return nullptr;
        const auto& ns=n->components[0];const auto& first=n->components[1];const auto& last=n->components[2];
        if(ns.kind!=NameComponentKind::Identifier||ns.template_keyword||ns.has_arguments||
           first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||first.arguments.size!=1||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments)return nullptr;
        const auto* ne=graph_.names.find(scope,ns.identifier);const auto* nb=ne?ne->type:nullptr;
        const auto* entity=nb&&nb->kind==BindingKind::Namespace&&nb->entity&&nb->entity->kind==EntityKind::Namespace?
            static_cast<const NamespaceEntity*>(nb->entity):nullptr;
        if(!entity||entity->owner!=scope||entity->is_inline||!entity->scope||entity->scope->parent!=scope||
           entity->scope->entity!=entity||nb->declared_in!=scope)return nullptr;
        const auto* ce=graph_.names.find(entity->scope,first.identifier);const auto* tag=ce?ce->tag:nullptr;
        const auto* cls=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        if(!cls||cls->owner!=entity->scope||tag->declared_in!=entity->scope||cls->name!=first.identifier||
           !transform_mask(cls,transform_pointer)||transform_member(cls)!=last.identifier)return nullptr;
        return cls;
    }
    bool type_only_remove_pointer(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||list->parameters.size!=1||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class)return false;
        const auto* wp=list->parameters[0];
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* w=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||w->has_base_clause||!w->bases.empty()||w->attributes||w->pack||
           !plain_name(w->name)||w->name->global||w->name->components.size!=1||w->members.size!=1||
           !w->members[0]||w->members[0]->kind!=DeclKind::Alias||!step(t.location)||!step(w->members[0]->location))return false;
        const auto& a=static_cast<const AliasDecl&>(*w->members[0]);
        const auto* b=a.declared;const auto* owner=b&&b->entity?b->entity->owner:nullptr;
        const auto* cls=owner&&owner->kind==ScopeKind::Class&&owner->entity&&owner->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(owner->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;const auto* h=f?f->head:nullptr;
        if(!cls||!f||!h||f->role!=TemplateRole::Template||f->definition!=w||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->partials||f->partial_positions||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||cls->scope!=owner||owner->entity!=cls||
           !f->definition_parameters||owner->parent!=f->definition_parameters||cls->name!=w->name->last().identifier||
           !cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||!checked_type(cls->type)||
           !cls->complete||!cls->empty||cls->anonymous||cls->dynamic||cls->polymorphic||cls->members||cls->member_count||
           cls->bases||cls->base_count||cls->user_declared_constructor||cls->has_conversion_functions||
           cls->dependent_bases||cls->inherits_constructors||cls->members_initialized||cls->pack||cls->packed||
           cls->may_alias||cls->alignment_request||h->count!=1||h->trailing_pack!=1||!h->parameters||
           !selector_type_head(wp,h->parameters[0],f->definition_parameters,0,false,
              h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr))return false;
        const auto* ce=graph_.names.find(cls->owner,cls->name);
        if(!ce||!ce->tag||!IsClassTemplate(ce->tag)||ce->tag->entity!=cls||ce->tag->declared_in!=cls->owner)return false;
        if(a.attributes||!a.name||!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||
           !b->entity||b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner||b->declared_in!=owner||
           !same_type(b->type,b->entity->type))return false;
        const auto* me=graph_.names.find(owner,a.name);if(!me||me->type!=b)return false;
        const auto* n=transform_name(a.type);const auto* scope=cls->owner;
        if(!n||n->global||n->components.size!=1||n->last().kind!=NameComponentKind::Identifier||
           n->last().template_keyword||!n->last().has_arguments||n->last().arguments.size!=3)return false;
        const auto* ce2=graph_.names.find(scope,n->last().identifier);const auto* cb=ce2?ce2->type:nullptr;
        const auto si=bool_selector_forward_aliases_.find(cb);
        if(si==bool_selector_forward_aliases_.end()||!cb||cb->declared_in!=scope||cb->entity->owner!=scope)return false;
        const auto* sel=si->second;const auto sp=bool_selector_patterns_.find(sel);
        if(sp==bool_selector_patterns_.end()||sp->second.enable||!sp->second.partial)return false;
        const auto& test=n->last().arguments[0];const auto& yes=n->last().arguments[1];const auto& no=n->last().arguments[2];
        const auto* e=test.expression;
        if(test.pack||test.type||!e||e->kind!=ExprKind::Id||yes.pack||yes.expression||!yes.type||
           !selector_written_type_arg(no,wp->name))return false;
        const auto* pn=static_cast<const IdExpr*>(e)->name;
        if(!pn||pn->global||pn->typename_keyword||pn->components.size!=2)return false;
        const auto& pf=pn->components[0];const auto& pl=pn->components[1];
        if(pf.kind!=NameComponentKind::Identifier||pf.template_keyword||!pf.has_arguments||pf.arguments.size!=1||
           !selector_written_type_arg(pf.arguments[0],wp->name)||pl.kind!=NameComponentKind::Identifier||
           pl.template_keyword||pl.has_arguments)return false;
        const auto* pe=graph_.names.find(scope,pf.identifier);const auto* pt=pe?pe->tag:nullptr;
        const auto* pred=pt&&IsClassTemplate(pt)&&pt->entity&&pt->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(pt->entity):nullptr;
        const auto pi=pointer_delegates_.find(pred);
        if(pi==pointer_delegates_.end()||pred->owner!=scope||pt->declared_in!=scope||pred->name!=pf.identifier||
           pl.identifier!=predicate_value_name(pi->second.impl))return false;
        const auto* yn=transform_name(yes.type);const auto* impl=qualified_pointer_transform(yn,scope);
        if(!impl)return false;
        const auto& ia=yn->components[1].arguments[0];
        if(ia.pack||ia.expression||!ia.type)return false;
        const auto* cn=transform_name(ia.type);const auto* cv=transform_named_alias(cn,scope);
        const auto ci=cv_compositions_.find(cv);
        if(ci==cv_compositions_.end()||ci->second.ref_first||cv!=pi->second.cv||
           !selector_written_type_arg(cn->last().arguments[0],wp->name))return false;
        // Actual selected dependent conditional member, not a spelling-based result.
        const auto* ty=b->type;
        if(!ty||ty->kind!=TypeKind::TemplateParameter||ty->cv||!ty->entity||ty->entity->kind!=EntityKind::TemplateParameter||!checked_type(ty))return false;
        const auto* m=static_cast<const TemplateParameterEntity*>(ty->entity);
        if(m->name!=sp->second.member||m->non_type||m->pack||m->template_template||!m->qualifier||!m->canonical||
           m->canonical->name!=m->name||!m->canonical->qualifier||!same_type(m->qualifier,m->canonical->qualifier))return false;
        const auto* qt=m->qualifier;
        const auto* inst=qt->kind==TypeKind::Class&&!qt->cv&&qt->entity&&qt->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(qt->entity):nullptr;
        const auto* sf=inst?inst->templ:nullptr;
        if(!sf||sf->role!=TemplateRole::Specialization||!sf->dependent||sf->partial||sf->explicit_specialization||
           sf->explicit_instantiation||sf->extern_instantiation||sf->alias_stand_in||sf->pattern!=sel||
           sf->argument_count!=3||!sf->arguments||!same_type(qt,inst->type))return false;
        const auto* param=h->parameters[0]->type;const auto* v=sf->arguments[0];
        const auto* pp=sf->pattern->templ->head->parameters[0];
        if(!pp||!pp->value_type||pp->value_type->kind!=TypeKind::Fundamental||pp->value_type->fundamental!=FundamentalType::Bool||
           !v||v->kind!=TypeKind::TemplateParameter||!v->entity||v->entity->kind!=EntityKind::TemplateParameter||!checked_type(v))return false;
        const auto* ph=static_cast<const TemplateParameterEntity*>(v->entity);
        if(!ph->non_type||ph->pack||ph->template_template||ph->qualifier||!ph->canonical||ph->expression!=e||
           (ph->expression_scope!=owner&&ph->expression_scope!=f->definition_parameters)||
           !same_type(v,ph->type)||ph->canonical->expression!=e||ph->canonical->expression_scope!=ph->expression_scope||
           !ph->canonical->non_type||ph->canonical->pack||ph->canonical->template_template||!same_type(v,ph->canonical->type))return false;
        if((ph->value_type||ph->canonical->value_type)&&
           (!same_type(ph->value_type,pp->value_type)||!same_type(ph->canonical->value_type,pp->value_type)))return false;
        const auto* outer=transform_argument(sf->arguments[1],impl,transform_member(impl));
        if(!same_type(transform_argument(outer,cv,transform_member(cv)),param)||!same_type(sf->arguments[2],param))return false;
        if(!remove_pointer_patterns_.emplace(cls,RemovePointerPattern{a.name,sel,pred,impl,cv}).second||
           !type_only_patterns_.insert(cls).second)return false;
        ++out_.remove_pointer_pattern_checks;return true;
    }
    bool type_only_remove_pointer_forward(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||list->parameters.size!=1||TemplateConstraint(t)||!d||d->kind!=DeclKind::Alias)return false;
        const auto* wp=list->parameters[0];
        const auto& a=static_cast<const AliasDecl&>(*d);const auto* b=a.declared;
        if(!wp||a.attributes||!a.name||!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||
           b->entity->kind!=EntityKind::AliasTemplate||b->name!=a.name||!b->declared_in||
           b->declared_in->kind!=ScopeKind::Namespace||b->entity->owner!=b->declared_in||
           !same_type(b->type,b->entity->type))return false;
        const auto* ae=static_cast<const AliasTemplateEntity*>(b->entity);const auto* h=ae->head;
        const auto* entry=graph_.names.find(b->declared_in,a.name);
        if(!entry||entry->type!=b||!h||h->count!=1||h->trailing_pack!=1||!h->parameters||ae->discarded)return false;
        const auto* p=h->parameters[0];const auto* scope=p?p->owner:nullptr;
        if(!scope||scope->parent!=b->declared_in||!selector_type_head(wp,p,scope,0,false,
           h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr))return false;
        const auto* n=transform_name(a.type);
        if(!n||n->global||!n->typename_keyword||n->components.size!=2)return false;
        const auto& first=n->components[0];const auto& last=n->components[1];
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||first.arguments.size!=1||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments)return false;
        const auto* e=graph_.names.find(b->declared_in,first.identifier);const auto* tag=e?e->tag:nullptr;
        const auto* cls=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        auto it=remove_pointer_patterns_.find(cls);
        if(it==remove_pointer_patterns_.end()||cls->owner!=b->declared_in||tag->declared_in!=b->declared_in||
           cls->name!=first.identifier||it->second.member!=last.identifier||
           !selector_written_type_arg(first.arguments[0],wp->name)||
           !same_type(dependent_member_argument(ae->type,cls,it->second.member),p->type))return false;
        ++out_.remove_pointer_forward_checks;return true;
    }
    const Type* checked_remove_pointer_member(const ClassEntity* cls,const Identifier* member) {
        if(!cls||!cls->scope||!member)return nullptr;
        const auto* e=graph_.names.find(cls->scope,member);const auto* b=e?e->type:nullptr;
        if(!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||b->entity->kind!=EntityKind::Typedef||
           b->entity->owner!=cls->scope||b->declared_in!=cls->scope||!same_type(b->type,b->entity->type))return nullptr;
        return b->type;
    }
    bool type_only_remove_pointer_concrete_alias(const Binding* binding) {
        const auto* ty=binding?binding->type:nullptr;
        const auto* cls=ty&&ty->kind==TypeKind::Class&&!ty->cv&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->argument_count!=1||!f->arguments||
           !binding->declared_in||binding->declared_in->kind!=ScopeKind::Namespace||!binding->entity||
           binding->entity->owner!=binding->declared_in||!same_type(ty,cls->type)||!cls->complete||!cls->empty||
           cls->members||cls->member_count||cls->bases||cls->base_count||cls->dynamic||cls->polymorphic||!cls->scope)return false;
        const auto it=remove_pointer_patterns_.find(f->pattern);
        if(it==remove_pointer_patterns_.end()||!cv_query_operand(f->arguments[0]))return false;
        const auto& shape=it->second;const auto* arg=f->arguments[0];
        const auto* pred=analyzer_.existing_unary_class_specialization(shape.predicate,arg);
        const Type* normalized=nullptr;const ClassEntity* boolean=nullptr;
        if(!pred||!pred->templ||pred->templ->pattern!=shape.predicate||!checked_pointer_delegate_instance(pred,normalized,boolean)||
           !same_type(pred->templ->arguments[0],arg)||!boolean||!normalized)return false;
        const auto* value=boolean->templ->arguments[1];const bool is_pointer=normalized->kind==TypeKind::Pointer&&!normalized->cv;
        const auto* impl=analyzer_.existing_unary_class_specialization(shape.impl,normalized);
        const auto* sf=impl?impl->templ:nullptr;const auto si=simple_transforms_.find(shape.impl);
        if(si==simple_transforms_.end()||!transform_mask(shape.impl,transform_pointer)||!si->second.pointer_partial||
           !sf||sf->role!=TemplateRole::Specialization||sf->dependent||sf->explicit_specialization||sf->explicit_instantiation||
           sf->extern_instantiation||sf->alias_stand_in||sf->pattern!=shape.impl||sf->argument_count!=1||!sf->arguments||
           !same_type(sf->arguments[0],normalized)||(is_pointer?sf->partial!=si->second.pointer_partial:sf->partial!=nullptr)||
           !impl->complete||!impl->empty||impl->members||impl->member_count||impl->bases||impl->base_count||impl->dynamic||impl->polymorphic)return false;
        const auto* yes=checked_remove_pointer_member(impl,si->second.member);
        if(!same_type(yes,is_pointer?normalized->element:normalized))return false;
        const auto* selector=analyzer_.existing_bool_selector_specialization(shape.selector,value,yes,arg);
        const auto* cf=selector?selector->templ:nullptr;const auto ci=bool_selector_patterns_.find(shape.selector);
        if(ci==bool_selector_patterns_.end()||ci->second.enable||!ci->second.partial||!cf||
           cf->role!=TemplateRole::Specialization||cf->dependent||cf->explicit_specialization||cf->explicit_instantiation||
           cf->extern_instantiation||cf->alias_stand_in||cf->pattern!=shape.selector||cf->argument_count!=3||!cf->arguments||
           !same_type(cf->arguments[0],value)||!same_type(cf->arguments[1],yes)||!same_type(cf->arguments[2],arg)||
           (is_pointer?cf->partial!=nullptr:cf->partial!=ci->second.partial)||!selector->complete||!selector->empty||
           selector->members||selector->member_count||selector->bases||selector->base_count||selector->dynamic||selector->polymorphic)return false;
        const auto* expected=is_pointer?yes:arg;
        if(!same_type(checked_remove_pointer_member(selector,ci->second.member),expected)||
           !same_type(checked_remove_pointer_member(cls,shape.member),expected)||
           !remove_pointer_concrete_aliases_.emplace(binding,CvConcrete{shape.member,expected}).second)return false;
        ++out_.remove_pointer_concrete_checks;++out_.remove_pointer_cv_checks;++out_.remove_pointer_predicate_checks;
        ++out_.remove_pointer_impl_checks;++out_.remove_pointer_selector_checks;return true;
    }
    bool audit_remove_pointer_patterns() {
        for(const auto& [cls,shape]:remove_pointer_patterns_) {
            if(!step(UINT32_MAX))return false;
            if(!transform_mask(shape.impl,transform_pointer)||!pointer_delegates_.contains(shape.predicate)||
               !cv_compositions_.contains(shape.cv)||!bool_selector_patterns_.contains(shape.selector)) {
                unknown(UINT32_MAX,"remove_pointer family differs from checked exact transformation");return false;
            }
        }
        return true;
    }
    bool type_only_remove_pointer_result_alias(const AliasDecl& a) {
        // Only direct same-namespace checked concrete alias::member.
        // Inert pointer/reference type identity does not admit a use.
        if(remove_pointer_concrete_aliases_.empty())return false;
        const auto* b=a.declared;const auto* n=transform_name(a.type);
        if(a.attributes||!a.name||!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||
           b->entity->kind!=EntityKind::Typedef||!b->declared_in||b->declared_in->kind!=ScopeKind::Namespace||
           b->entity->owner!=b->declared_in||!plain_name(n)||n->global||n->components.size!=2)return false;
        const auto* e=graph_.names.find(b->declared_in,n->components[0].identifier);const auto* concrete=e?e->type:nullptr;
        auto it=remove_pointer_concrete_aliases_.find(concrete);
        if(it==remove_pointer_concrete_aliases_.end()||it->second.result_counted||it->second.member!=n->last().identifier||
           !binding_identity(b)||!same_type(b->type,it->second.result))return false;
        it->second.result_counted=true;++out_.remove_pointer_result_checks;++out_.lookup_identity_checks;return true;
    }

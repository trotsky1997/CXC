// SPDX-License-Identifier: Apache-2.0
// Two SFINAE selectors. Keep the discarded argument in each partial; never
// infer substitution success from a void_t alias or a dependent bool.
    struct InvokeSelector {
        const ClassEntity* predicate=nullptr;
        const Identifier* member=nullptr;
        bool wrapped=false;
    };
    std::unordered_set<const AliasTemplateEntity*> checked_void_packs_;
    std::unordered_set<const FunctionEntity*> invoke_probes_;
    std::unordered_map<const ClassEntity*,InvokeSelector> invoke_selectors_;
    std::unordered_map<const ClassEntity*,const ClassEntity*> invoke_results_;
    std::unordered_set<const ClassEntity*> invoke_conversions_;
    bool audit_invocations() {
        for(const auto& [primary,s]:invoke_selectors_) {
            const auto loc=primary->templ->definition->location;
            if(!step(loc))return false;
            if(!s.member||!s.wrapped) {
                unknown(loc,"missing checked invocation partial or forwarding base");return false;
            }
        }
        return true;
    }
    bool invocation_demand(const Entity* entity) const {
        if(!entity||entity->kind!=EntityKind::Function||invoke_probes_.empty())return false;
        const auto* f=static_cast<const FunctionEntity*>(entity);
        return invoke_probes_.contains(f)||invoke_probes_.contains(f->primary)||invoke_probes_.contains(PatternOf(f));
    }
    static const Name* invocation_name(const TypeId* t) {
        if(!t||t->specifiers.size!=1||!selector_empty_declarator(t->declarator))return nullptr;
        const auto& s=t->specifiers[0];
        return s.kind==DeclSpecKind::Name?s.name:nullptr;
    }
    static bool invoke_component(const NameComponent& part,uint32_t count) {
        return part.kind==NameComponentKind::Identifier&&part.identifier&&!part.template_keyword&&
            !part.expanded&&part.has_arguments==(count!=0)&&part.arguments.size==count;
    }
    static bool invoke_base(const BaseSpecifier& b,bool dependent) {
        return !b.is_virtual&&!b.virtual_first&&!b.pack&&b.dependent==dependent&&
            (!b.has_access||b.access==TokenKind::KW_PUBLIC)&&b.name&&!b.name->global&&
            !b.name->typename_keyword&&!b.name->dependent_qualifier;
    }
    const Binding* invoke_import(const ClassEntity* cls,const Identifier* name) {
        const auto* sub=cls->owner;
        const auto* parent=sub->parent;
        const auto* e=parent?graph_.names.find(parent,name):nullptr;
        const auto* b=e?e->type:nullptr;
        if(!b||parent->kind!=ScopeKind::Namespace||b->declared_in!=parent||!b->introduced_by_using||
           b->name!=name||!b->entity||sub->directives||graph_.names.find(sub,name)||
           graph_.names.find(cls->templ->definition_parameters,name))return nullptr;
        return shape_import(b);
    }
    bool invoke_primary(const TemplateDecl& t,const ClassEntity* cls,const ClassSpecifier* w) {
        const auto* f=cls->templ;const auto* h=f->head;
        const auto* p=h->parameters[0];const auto* wp=t.parameters->parameters[0];
        const bool returns=w->has_base_clause;
        if(!f->partials||!f->partials->templ||f->partials->templ->next_partial||f->partial_positions||
           h->count!=3||h->trailing_pack!=(returns?3u:2u)||wp->kind!=TemplateParameterKind::Type||
           wp->name||wp->pack||wp->default_type||wp->default_value||p->non_type||p->template_template||
           p->pack||p->name||p->index||!p->canonical||!p->type||p->type->kind!=TypeKind::TemplateParameter||
           !same_type(p->canonical->type,p->type)||!checked_type(p->type))return false;
        for(unsigned i=1;i<h->trailing_pack;++i)
            if(!selector_type_head(t.parameters->parameters[i],h->parameters[i],f->definition_parameters,
                                   i,false,nullptr,nullptr))return false;
        const ClassEntity* predicate=nullptr;
        if(!returns) {
            if(!t.parameters->parameters[2]->pack||!shape_named_pack(t,h,f->definition_parameters,2))return false;
        }else{
            const auto& wb=w->bases[0];
            if(!invoke_base(wb,false)||!plain_name(wb.name)||wb.name->qualified())return false;
            const auto* b=invoke_import(cls,wb.name->last().identifier);
            const auto* base=same_type_base(cls,false);
            if(!b||!base||b->entity->kind!=EntityKind::Typedef||!same_type(base->type,b->type))return false;
            predicate=base->templ->pattern;
        }
        return invoke_selectors_.emplace(cls,InvokeSelector{predicate}).second;
    }
    const ClassEntity* invocation_instance(const Type* type,uint32_t count) {
        const auto* c=type&&!type->cv?ClassOf(type):nullptr;
        const auto* f=c?c->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||!f->dependent||f->partial||!f->pattern||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           f->alias_stand_in||f->argument_count!=count||!f->arguments||!same_type(type,c->type)||
           !checked_type(type)||c->complete||c->scope||c->layout!=FactState::NotStarted)return nullptr;
        return c;
    }
    const Type* invoke_discard(const ClassEntity* cls,const TemplateArgument& arg,const TypeId*& written) {
        const auto* n=invocation_name(arg.type);
        if(!n||n->global||n->typename_keyword||n->components.size!=1||arg.pack||arg.expression||
           !invoke_component(n->last(),1))return nullptr;
        const auto& a=n->last().arguments[0];
        const auto* b=invoke_import(cls,n->last().identifier);
        const auto* alias=b&&b->entity->kind==EntityKind::AliasTemplate?
            static_cast<const AliasTemplateEntity*>(b->entity):nullptr;
        const auto* c=invocation_instance(cls->templ->arguments[0],1);
        if(!alias||!checked_void_packs_.contains(alias)||!c||alias->stand_in!=c->templ->pattern||
           !a.type||a.expression||a.pack)return nullptr;
        const auto* pack=c->templ->arguments[0];
        if(!pack||pack->kind!=TypeKind::Pack||pack->param_count!=1||!pack->params)return nullptr;
        written=a.type;
        return pack->params[0];
    }
    bool invoke_argument(const TemplateArgument& a,const Type* actual,const TemplateParameterEntity* p) {
        if(!actual||!shape_forward_arg(a,p))return false;
        if(p->pack) {
            if(actual->kind!=TypeKind::Pack||actual->param_count!=1||!actual->params||
               !actual->params[0]||actual->params[0]->kind!=TypeKind::Expansion)return false;
            actual=actual->params[0]->element;
        }
        return same_type(p->type,actual);
    }
    bool invoke_partial(const TemplateDecl& t,const ClassEntity* cls,const ClassSpecifier* w) {
        const auto* f=cls->templ;const auto& args=w->name->last().arguments;
        auto it=invoke_selectors_.find(f->pattern);
        if(it==invoke_selectors_.end()||it->second.member||f->pattern->templ->partials!=cls||f->next_partial||
           args.size!=3||f->argument_count!=3||!f->arguments||f->head->count!=2||
           !shape_pattern_head(t,f->head,f->definition_parameters,cls->owner,cls->owner))return false;
        for(unsigned i=0;i<2;++i)
            if(!invoke_argument(args[i+1],f->arguments[i+1],f->head->parameters[i]))return false;
        const TypeId* written=nullptr;
        const auto* value=invoke_discard(cls,args[0],written);
        if(!value||value->kind!=TypeKind::TemplateParameter||value->cv||!value->entity||
           value->entity->kind!=EntityKind::TemplateParameter||!checked_type(value))return false;
        const auto* p=static_cast<const TemplateParameterEntity*>(value->entity);
        if(p->non_type||p->pack||p->template_template||p->pending||!p->canonical||!same_type(value,p->type))return false;
        auto& selector=it->second;
        if(selector.predicate) {
            if(f->head->trailing_pack!=2||!w->has_base_clause||!w->members.empty()||
               !invoke_conversion(cls,w->bases[0],selector.predicate,written,p))return false;
            selector.member=p->name;
        }else{
            if(f->head->trailing_pack!=1||w->has_base_clause||w->members.size!=1||
               !w->members[0]||w->members[0]->kind!=DeclKind::Alias||!step(w->members[0]->location))return false;
            const auto& a=static_cast<const AliasDecl&>(*w->members[0]);
            if(!a.name||a.attributes||!iterator_alias_binding(cls,a.declared,a.name)||
               !invoke_decltypes(cls,written,value,a))return false;
            selector.member=a.name;
        }
        return true;
    }
    bool invocation_declaration(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||t.kind!=DeclKind::Template||!t.declaration||!t.parameters||
           t.parameters->parameters.size<2||t.parameters->parameters.size>3||TemplateConstraint(t))return false;
        if(t.declaration->kind==DeclKind::Alias)return invoke_alias(t,owner);
        if(t.declaration->kind==DeclKind::Simple)return t.parameters->parameters.size==3&&
            !invoke_conversions_.empty()&&type_only_trivial_copy_forward(t,owner);
        if(t.declaration->kind!=DeclKind::Class)return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(!w||!w->name||w->name->components.empty()||w->bases.size!=unsigned(w->has_base_clause))return false;
        const bool partial=w->name->last().has_arguments;
        const bool primary=!partial&&t.parameters->parameters.size==3&&t.parameters->parameters[0]&&
            !t.parameters->parameters[0]->name;
        if((!partial&&!w->members.empty())||(!primary&&invoke_selectors_.empty()))return false;
        const auto* cls=shape_skeleton(t,owner,w,primary&&w->has_base_clause);
        if(!cls)return false;
        if(partial) {
            if(!invoke_partial(t,cls,w))return false;
        }else if(primary) {
            if(!invoke_primary(t,cls,w))return false;
        }else if(!invoke_wrapper(t,cls,w))return false;
        if(!type_only_patterns_.insert(cls).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }

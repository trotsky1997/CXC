// SPDX-License-Identifier: Apache-2.0
// A two-type selector with a builtin dependent bool default. No storage,
// operator or value use is implied by proving this declaration family.
    struct IntegralGuard {
        const ClassEntity* partial=nullptr;
        const Identifier* member=nullptr;
    };
    std::unordered_map<const ClassEntity*,IntegralGuard> integral_guards_;
    std::unordered_map<const Binding*,const ClassEntity*> integral_aliases_;
    std::unordered_set<const ClassEntity*> integral_projections_;
    bool integral_guard_declaration(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||t.kind!=DeclKind::Template||!t.declaration||!t.parameters)return false;
        const auto& params=t.parameters->parameters;
        if(params.size<2||params.size>3||!params[0]||params[0]->kind!=TemplateParameterKind::Type||
           !params[1]||params[1]->kind!=TemplateParameterKind::Type)return false;
        if(params.size==3) {
            if(!params[2]||!params[2]->default_value)return false;
        }else if(integral_guards_.empty())return false;
        if(t.declaration->kind==DeclKind::Class)return type_only_bool_selector(t,owner);
        return params.size==2&&t.declaration->kind==DeclKind::Alias&&type_only_bool_selector_alias(t,owner);
    }
    bool integral_guard_head(const TemplateDecl& t,const TemplateHead* h,const Scope* scope,const Scope* owner) {
        if(!scope||scope->parent!=owner||!NativeStrictTemplateAudit::unconstrained(analyzer_,h))return false;
        for(uint32_t i=0;i<2;++i)
            if(!selector_type_head(t.parameters->parameters[i],h->parameters[i],scope,i,false,
                  h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr)||
               h->parameters[i]->owner!=scope)return false;
        return true;
    }
    bool integral_guard_class(const TemplateDecl& t,const Scope* owner,const ClassEntity* cls,
                              const Binding* tag,bool partial) {
        const auto* f=cls->templ;
        const auto* h=f->head;
        const auto* scope=f->definition_parameters;
        const auto* w=f->definition;
        if(cls->owner!=owner||tag->introduced_by_using||h->count!=(partial?2u:3u)||
           !integral_guard_head(t,h,scope,owner))return false;
        if(!partial) {
            const auto* written=t.parameters->parameters[2];
            const auto* expr=written->default_value;
            if(!w->members.empty()||tag->entity!=cls||!expr||!step(expr->location)||
               !h->default_values||h->default_values[2]!=expr||(h->defaults&&h->defaults[2])||
               !selector_bool_head(written,h->parameters[2],scope,true,2,expr)||h->parameters[2]->owner!=scope||
               !exchange_trait(expr,h->parameters[0]->name,GnuTrait::IsIntegral)||
               !integral_guards_.emplace(cls,IntegralGuard{}).second)return false;
            ++out_.type_only_selector_empty_primary_checks;
        }else {
            const auto* primary=f->pattern;
            auto it=integral_guards_.find(primary);
            if(it==integral_guards_.end()||it->second.partial||primary->owner!=owner||tag->entity!=primary||
               !f->arguments||f->argument_count!=3||w->members.size!=1||!w->members[0]||
               w->members[0]->kind!=DeclKind::Alias||!step(w->members[0]->location))return false;
            const auto& alias=static_cast<const AliasDecl&>(*w->members[0]);
            if(!selector_member(cls,alias,h->parameters[1]))return false;
            const auto& args=w->name->last().arguments;
            for(uint32_t i=0;i<2;++i)
                if(!selector_written_type_arg(args[i],h->parameters[i]->name)||
                   !same_type(f->arguments[i],h->parameters[i]->type))return false;
            const auto* arg=f->arguments[2];
            if(args[2].type||args[2].pack||!expected_true(args[2].expression)||!arg||arg->kind!=TypeKind::Value||
               arg->entity||arg->bound!=1||!same_type(arg->element,primary->templ->head->parameters[2]->value_type)||
               !checked_type(arg))return false;
            it->second={cls,alias.name};
            ++out_.type_only_template_alias_checks;
            ++out_.type_only_template_partial_checks;
        }
        if(!type_only_patterns_.insert(cls).second)return false;
        ++out_.type_only_template_checks;
        return true;
    }
    // Verify the dependent member and the *actual* default argument kept
    // by sema. An explicit third argument cannot stand in for the builtin.
    bool integral_member(const Type* result,const ClassEntity* primary,const Type* input,const Type* output) {
        const auto it=integral_guards_.find(primary);
        if(it==integral_guards_.end()||!it->second.partial||!result||result->kind!=TypeKind::TemplateParameter||
           result->cv||!result->entity||result->entity->kind!=EntityKind::TemplateParameter||!checked_type(result))return false;
        const auto* m=static_cast<const TemplateParameterEntity*>(result->entity);
        if(m->name!=it->second.member||m->non_type||m->pack||m->template_template||!m->qualifier||!m->canonical||
           m->canonical->name!=m->name||!same_type(m->qualifier,m->canonical->qualifier))return false;
        const auto* q=m->qualifier;
        const auto* cls=q->kind==TypeKind::Class&&!q->cv&&q->entity&&q->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(q->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||!f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->pattern!=primary||
           !same_type(q,cls->type)||f->argument_count!=3||!f->arguments||
           !same_type(f->arguments[0],input)||!same_type(f->arguments[1],output))return false;
        const auto* arg=f->arguments[2];
        if(!arg||arg->kind!=TypeKind::TemplateParameter||!arg->entity||
           arg->entity->kind!=EntityKind::TemplateParameter||!checked_type(arg))return false;
        const auto* v=static_cast<const TemplateParameterEntity*>(arg->entity);
        const auto* h=primary->templ->head;
        if(!v->non_type||v->pack||v->template_template||v->canonical!=v||v->qualifier||v->pending||
           v->packs||v->nested_packs||v->fixed||v->this_type||!same_type(arg,v->type)||
           v->expression!=h->default_values[2]||v->expression_scope!=primary->templ->definition_parameters)return false;
        integral_projections_.insert(cls);
        return true;
    }
    bool integral_guard_instance(const SpecializationKey& key,const Entity* entity) {
        const auto* c=entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(entity):nullptr;
        const auto* f=c?c->templ:nullptr;
        const auto* primary=key.primary->kind==EntityKind::Class?static_cast<const ClassEntity*>(key.primary):nullptr;
        if(!integral_guards_.contains(primary))return !f||!integral_guards_.contains(f->pattern);
        // Only the exact dependent projections checked above may occur,
        // including in unevaluated contexts. Sema caches both the supplied
        // two arguments and the same specialization with its default filled.
        // The third argument on f was already proved by integral_member.
        if(!integral_projections_.contains(c)||c->scope||c->complete||c->layout!=FactState::NotStarted||
           c->name!=primary->name||c->owner!=primary->owner||!f||f->pattern!=primary||f->definition||
           f->definition_parameters||f->definition_state!=FactState::NotStarted||
           (key.count!=2&&key.count!=3)||!key.arguments)return false;
        for(uint32_t i=0;i<key.count;++i)
            if(!same_type(f->arguments[i],key.arguments[i]))return false;
        return true;
    }
    bool integral_guard_alias(const TemplateDecl& t,const Scope* owner,const Binding* b,
                              const AliasTemplateEntity* a,const Scope* scope) {
        const auto* h=a->head;
        if(b->declared_in!=owner||b->introduced_by_using||!integral_guard_head(t,h,scope,owner))return false;
        const auto* n=static_cast<const AliasDecl&>(*t.declaration).type->specifiers[0].name;
        if(!n||n->global||!n->typename_keyword||n->components.size!=2)return false;
        const auto& first=n->components[0];const auto& last=n->last();
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||
           first.arguments.size!=2||last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments)return false;
        for(uint32_t i=0;i<2;++i)
            if(!selector_written_type_arg(first.arguments[i],h->parameters[i]->name))return false;
        const auto* entry=graph_.names.find(owner,first.identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||tag->declared_in!=owner||!tag->entity||tag->entity->kind!=EntityKind::Class)return false;
        const auto* primary=static_cast<const ClassEntity*>(tag->entity);
        const auto it=integral_guards_.find(primary);
        if(it==integral_guards_.end()||it->second.member!=last.identifier||
           !integral_member(a->type,primary,h->parameters[0]->type,h->parameters[1]->type)||
           !integral_aliases_.emplace(b,primary).second)return false;
        ++out_.type_only_forward_alias_checks;
        return true;
    }
    bool audit_integral_guards() {
        if(integral_guards_.empty())return true;
        for(const auto* c:analyzer_.explicit_class_instantiations()) {
            if(!step(UINT32_MAX))return false;
            if(!c||integral_guards_.contains(c)||(c->templ&&integral_guards_.contains(c->templ->pattern))) {
                unknown(UINT32_MAX,"explicit instantiation of a declaration-only integral selector");return false;
            }
        }
        for(const auto& [cls,guard]:integral_guards_) {
            if(!step(cls->templ->definition->location))return false;
            if(!guard.partial) {
                unknown(cls->templ->definition->location,"missing checked integral selector specialization");return false;
            }
        }
        return true;
    }

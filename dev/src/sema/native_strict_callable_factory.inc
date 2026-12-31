// SPDX-License-Identifier: Apache-2.0
// Each factory mentions precisely the same dependent type in its result
// and its return expression. Utility decay can have introduced one of
// those keys first. Validate its owner and reconcile that request once.
    bool callable_result(const Name* n,const TemplateParameterEntity* p,bool cv,
                         const Scope* scope,unsigned limit) {
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !invoke_component(n->last(),1)||n->last().identifier!=callable_.reference->name||
           !element_lookup(scope,callable_.owner,n->last().identifier,n->location,limit))return false;
        const auto& a=n->last().arguments[0];
        if(!cv)return selector_written_type_arg(a,p->name);
        return !a.pack&&!a.expression&&a.type&&a.type->specifiers.size==2&&
            search_word(a.type->specifiers[0],TokenKind::KW_CONST)&&view_named(a.type->specifiers[1],p->name)&&
            selector_empty_declarator(a.type->declarator);
    }
    bool callable_factory(const TemplateDecl& t,const Scope* owner) {
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        const auto* h=f?HeadOf(f):nullptr;
        const auto* a=d.declarator;
        if(!h||!h->ordinal||!f->template_parameters||f->template_parameters->directives||
           !probe_head(t,h,f->template_parameters,owner)||f->owner!=owner||!probe_name(a,d.declared,owner,true)||
           d.attributes||d.specifiers.size!=2||!search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR)||
           d.specifiers[1].kind!=DeclSpecKind::Name||!f->is_constexpr||f->is_consteval||!f->defined||
           !f->is_inline||!f->inline_member||f->member||f->deleted||f->internal_linkage||f->body!=&d.body||
           d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||!d.body.body||d.body.body->items.size!=1||
           !f->templated||f->instantiated||f->primary||PatternOf(f)||ArgumentsOf(f)||f->explicit_instantiation||
           f->explicit_specialization||f->extern_instantiation||f->is_operator||f->constraint_predicate||
           !f->nothrow||!f->exception_spec||f->noexcept_pending||f->default_arguments||
           f->contracts||!f->parameters||f->parameters!=a->suffixes[0].parameters||f->parameters->ellipsis||
           f->parameters->has_defaults||!f->scope||f->scope->parent!=f->template_parameters||f->scope->entity!=f||
           f->scope->directives||!f->scope->children||f->scope->children->bindings||f->scope->children->directives||
           f->scope->children->children||f->scope->children->next_sibling||!checked_type(f->type)||
           f->type->kind!=TypeKind::Function||f->type->param_count!=1||!f->type->params||f->type->variadic||
           f->parameters->parameters.size!=1||f->definition_location!=d.location+1||!f->definition_ordinal||
           f->definition_ordinal!=d.declared->ordinal||!explicit_abi_supported(f)||!binding_identity(d.declared)||
           !isolated_at(f->owner,h->ordinal)||f->templ->definition_type||f->templ->trailing_result)return false;
        const auto& suffix=a->suffixes[0];
        const auto* p=h->parameters[0];
        const auto* x=f->parameters->parameters[0];
        const auto* type=f->type->params[0];
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand||
           suffix.qualifiers[0].noexcept_operand||!x||x->default_argument||x->explicit_object||
           !cast_reference_declarator(x->declarator,TokenKind::OP_AMP,false,false)||!checked_type(type)||
           type->kind!=TypeKind::LValueReference||type->cv||!checked_type(type->element))return false;
        const bool cv=type->element->cv==kConst;
        const auto* id=x->declarator->name->last().identifier;
        const auto* result=f->type->element;
        if(callable_.makers[cv]||type->element->cv!=(cv?kConst:0)||!same_type(type->element->unqualified,p->type)||
           x->specifiers.size!=1+unsigned(cv)||(cv&&!search_word(x->specifiers[0],TokenKind::KW_CONST))||
           !view_named(x->specifiers[cv],p->name)||!exchange_parameter(f->scope,f->scope->bindings,id,type)||
           f->scope->bindings->next||!checked_type(result)||result->cv||result->kind!=TypeKind::Class||
           !callable_result(d.specifiers[1].name,p,cv,p->owner,h->ordinal))return false;
        const auto* form=ClassOf(result);
        const auto* cf=form?form->templ:nullptr;
        if(!cf||cf->role!=TemplateRole::Specialization||cf->pattern!=callable_.reference||!cf->dependent||
           cf->primary_arguments==cv||cf->argument_count!=1||!cf->arguments||
           !same_type(cf->arguments[0],type->element)||cf->explicit_specialization||cf->explicit_instantiation||
           cf->extern_instantiation||cf->alias_stand_in||cf->partial||cf->partials||cf->enclosing||cf->definition||
           cf->definition_parameters||cf->definition_state!=FactState::NotStarted||form->complete||form->scope||
           form->members||form->member_count||form->layout!=FactState::NotStarted||form->owner!=owner||
           form->name!=callable_.reference->name||form->key!=TokenKind::KW_CLASS||
           !cf->binding||!cf->binding->hidden||cf->binding->entity!=form||!same_type(cf->binding->type,result))return false;
        const auto* ret=inert_return(d.body.body->items[0]);
        if(!ret||ret->kind!=ExprKind::FunctionalCast||ret->facts||ret->adl_only)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*ret);
        if(cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name||cast.braced||cast.arguments.size!=1||
           cast.compound_type||cast.compound_storage||cast.compound_static||cast.compound_static_copy||
           !iterator_id(cast.arguments[0],id)||
           !callable_result(cast.type[0].name,p,cv,f->scope->children,h->ordinal))return false;
        const auto prior=element_steps_.find(callable_.reference);
        if(cf->specialization_location!=d.specifiers[1].name->last().location&&
           (cv||prior==element_steps_.end()||prior->second.formation!=form))return false;
        // Register the same missing-deleted-overload obligation as a
        // reference view. Only a matching const T&& deletion discharges it.
        if(!pending_const_views_.insert(f).second||!access_.methods.insert(f).second)return false;
        callable_.makers[cv]=f;
        callable_.results[cv]=form;
        callable_.claims|=4u<<unsigned(cv);
        ++out_.lookup_identity_checks;
        return true;
    }
    bool callable_reconcile() {
        const auto* primary=callable_.reference;
        const auto prior=element_steps_.find(primary);
        const bool shared=prior!=element_steps_.end();
        // A post-definition forward cannot also be charged as an
        // earlier opaque primary. The parameter scopes record which
        // declaration actually established the definition.
        const bool earlier=primary->templ->head->parameters[0]->owner!=primary->templ->definition_parameters;
        if(earlier!=forwards_.contains(primary)||(earlier&&!shared)||
           !callable_.results[0]||!callable_.results[1]||
           callable_.results[0]->templ->dependent_repeats!=1u+unsigned(shared)||
           callable_.results[1]->templ->dependent_repeats!=1)return false;
        if(shared) {
            const auto& item=prior->second;
            if(item.role!=ElementRole::Wrapper||item.formation!=callable_.results[0]||
               item.projections||item.alternate||item.remove_ref||item.member)return false;
        }
        return forwards_.transfer_callable(primary);
    }

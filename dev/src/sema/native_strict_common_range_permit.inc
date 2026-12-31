// SPDX-License-Identifier: Apache-2.0
// Borrowing policy: false by default. Only a verified bounded view is
// admitted by the partial pattern; the narrow text alias has one exact
// full Boolean specialization, which must have no physical symbol.
    bool access_flag(const VariableEntity* v,const Initializer* init) {
        const auto* f=v?v->templ:nullptr;
        return f&&f->initializer==init&&v->is_constexpr&&v->defined&&!v->is_constinit&&!v->is_mutable&&
            !v->is_extern&&!v->is_static&&!v->is_thread_local&&!v->member&&!v->c_linkage&&!v->alignment_request&&
            !v->asm_gpr&&!graph_.symbol_attributes(v)&&!graph_.asm_label(v)&&
            graph_.object_alias_index.find(v)==PointerMap::kMissing&&v->owner==access_.owner&&
            v->name&&checked_type(v->type)&&v->type->kind==TypeKind::Fundamental&&
            v->type->fundamental==FundamentalType::Bool&&v->type->cv==kConst&&
            !f->auto_type&&!f->bound&&!f->next_partial&&!f->partials&&!f->demanded&&!f->explicit_definition;
    }
    bool access_policy(const TemplateDecl& t) {
        const auto& d=static_cast<const SimpleDecl&>(*t.declaration);
        using K=TokenKind;
        if(d.attributes||d.decomposition||d.declarators.size!=1||d.specifiers.size!=3||TemplateConstraint(t)||
           !search_word(d.specifiers[0],K::KW_INLINE)||!search_word(d.specifiers[1],K::KW_CONSTEXPR)||
           !search_word(d.specifiers[2],K::KW_BOOL))return false;
        const auto& x=d.declarators[0];
        const auto* init=x.initializer;
        const auto* expr=init?init->expression:nullptr;
        const auto* dec=x.declarator;
        if(!dec||dec->nested||dec->abstract||dec->attributes||dec->pack!=PackPosition::None||
           !dec->pointers.empty()||!dec->suffixes.empty()||dec->c_prototype_star||dec->c_nested_type_attributes||
           !expr||init->kind!=InitializerKind::Assign||!init->arguments.empty()||init->array_copy||
           expr->kind!=ExprKind::KeywordLiteral||static_cast<const KeywordLiteralExpr*>(expr)->keyword!=
               (access_.phase==7?K::KW_FALSE:K::KW_TRUE))return false;
        const auto* owner=access_.owner;
        if(access_.phase==7) {
            const auto* b=x.declared;
            if(!probe_name(dec,b,owner,false)||b->kind!=BindingKind::Variable||!b->entity||
               b->entity->kind!=EntityKind::Variable||!isolated_at(owner,b->ordinal))return false;
            const auto* v=static_cast<const VariableEntity*>(b->entity);
            const auto* e=graph_.names.find(owner,b->name);
            const auto* f=v->templ;
            if(!access_flag(v,init)||!e||e->value!=b||e->type||v->name!=b->name||!same_type(v->type,b->type)||
               !v->is_inline||v->constant!=ConstantState::Unknown||f->state!=FactState::NotStarted||f->pattern||
               f->argument_count||f->arguments||f->partial_positions!=1||!probe_head(t,f->head,f->parameters,owner)||
               !NativeStrictTemplateAudit::unconstrained(analyzer_,f->head)||!inert_shape_values_.insert(v).second)
                return false;
            access_.permit=v;
        }else {
            const auto* n=dec->name;
            const auto* primary=access_.permit;
            if(!primary||x.declared||!n||n->global||n->typename_keyword||n->dependent_qualifier||
               n->components.size!=1||!sequence_id(n->last(),primary,1))return false;
            const auto& arg=n->last().arguments[0];
            if(arg.expression||arg.pack||!arg.type)return false;
            if(access_.phase==8) {
                const auto* v=NativeStrictTemplateAudit::indexed_partial(analyzer_,primary,budget_);
                if(!access_flag(v,init)||v->name!=primary->name||!same_type(v->type,primary->type))return false;
                const auto* f=v->templ;
                const auto* h=f->head;
                if(f->pattern||!h||!h->ordinal||f->argument_count!=1||!f->arguments||!checked_type(f->arguments[0])||
                   f->arguments[0]->kind!=TypeKind::Class||f->arguments[0]->cv||f->scope!=f->parameters||
                   !NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
                   !sequence_parameters(t,h,owner,1,true,false,false,IndexKind::Storage,nullptr,loan_.primary->owner)||
                   h->parameters[0]->owner!=f->parameters||!same_type(h->parameters[1]->value_type,loan_.size->value_type))
                    return false;
                const auto* named=invocation_name(arg.type);
                if(!named||named->components.size!=1||!named->last().identifier||
                   !element_lookup(f->parameters,loan_.primary->owner,named->last().identifier,named->location,h->ordinal)||
                   !loan_fixed_form(ClassOf(f->arguments[0]),loan_.primary,named,h,true))return false;
            }else {
                const auto* alias=views_.entries[0].alias;
                const auto* named=invocation_name(arg.type);
                if(access_.phase!=9||!t.parameters->parameters.empty()||!alias||
                   !expected_param_name(named,alias->name)||alias->declared_in!=loan_.primary->owner||
                   graph_.names.find(owner,alias->name)||owner->directives)return false;
                const auto* type=alias->type->canonical;
                const auto* v=NativeStrictTemplateAudit::formed_flag(analyzer_,primary,type,nullptr);
                if(!access_flag(v,init)||!same_type(v->type,primary->type)||v->name!=primary->name||
                   v->constant!=ConstantState::Value||v->value.bits!=1||v->initializer_pending||
                   v->throwing_initializer||!expr->facts||expr->facts->value!=1)return false;
                const auto* f=v->templ;
                if(f->pattern!=primary||f->state!=FactState::Done||f->parameters||f->scope!=owner||f->head||
                   !f->binding||!f->binding->hidden||f->binding->entity!=v||f->binding->declared_in!=owner||
                   !same_type(f->binding->type,v->type)||f->argument_count!=1||!f->arguments||f->arguments[0]!=type||
                   !access_.requests.emplace(v,EndpointFamily::Request{primary,type,nullptr}).second)return false;
                access_.text=v;
                out_.unmaterialized_constants.push_back(v);
            }
        }
        ++out_.lookup_identity_checks;
        ++access_.phase;
        return true;
    }

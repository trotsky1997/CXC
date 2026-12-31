// SPDX-License-Identifier: Apache-2.0
// A dependent representation view. An accepted declaration cannot
// instantiate the reinterpretation, call a method or produce a pointer.
    bool loan_extent_expr(const Expr* expr,const TemplateHead* h) {
        using K=TokenKind;
        const auto* q=loan_cond(expr);
        const auto* n=h->parameters[1]->name;
        const auto* size=q?iterator_binary(q->else_expr,K::OP_STAR):nullptr;
        return size&&loan_compare(q->condition,n,K::OP_EQ,loan_.sentinel)&&iterator_id(q->then_expr,loan_.sentinel)&&
            iterator_id(size->left,n)&&loan_sizeof(size->right,h->parameters[0]->name);
    }
    bool loan_byte(const TypeId* written,const Scope* scope,const Type* type,unsigned limit,bool ptr,bool cv) {
        const unsigned i=cv;
        if(!written||written->specifiers.size!=i+1||(cv&&!search_word(written->specifiers[0],TokenKind::KW_CONST))||
           written->specifiers[i].kind!=DeclSpecKind::Name)return false;
        const auto* n=written->specifiers[i].name;
        const auto* owner=loan_.primary->owner;
        if(!plain_name(n)||n->qualified()||n->typename_keyword||
           !element_lookup(scope,owner,n->last().identifier,n->location,limit))return false;
        const auto* slot=graph_.names.find(owner,n->last().identifier);
        const auto* b=slot?slot->type:nullptr;
        if(!b||b!=slot->tag||b->declared_in!=owner||b->introduced_by_using||b->hidden||b->invisible||slot->value||
           !b->ordinal||b->ordinal>=limit||!enum_type(b->type)||!binding_identity(b)||!b->scoped||
           (loan_.byte&&b!=loan_.byte))return false;
        const auto* en=static_cast<const EnumEntity*>(b->entity);
        if(!en->defined||!en->scoped||!en->fixed||!en->underlying||
           en->underlying->fundamental!=FundamentalType::UnsignedChar||!en->definition||
           !en->definition->enumerators.empty())return false;
        if(ptr)return b==loan_.byte&&cast_reference_declarator(written->declarator,TokenKind::OP_STAR,true,false);
        loan_.byte=b;
        return selector_empty_declarator(written->declarator)&&checked_type(type)&&type->cv==(cv?kConst:0)&&
            same_type(type->unqualified,en->type);
    }
    bool loan_representation(const FunctionEntity* f,const Name* n,const Type* result,bool writable,bool local) {
        if(!n||n->components.size!=1||n->global||n->typename_keyword||n->dependent_qualifier||
           !sequence_id(n->last(),loan_.primary,2)||!checked_type(result)||result->cv||result->kind!=TypeKind::Class)
            return false;
        const auto* form=ClassOf(result);
        if(!record_form_identity(loan_.primary,form,false))return false;
        const auto* scope=local?f->scope->children:f->template_parameters;
        const auto& a=n->last().arguments;
        const auto* actual=form->templ->arguments;
        const auto* h=HeadOf(f);
        if(!element_lookup(scope,f->owner,loan_.primary->name,n->location,h->ordinal)||
           a[0].pack||a[0].expression||!loan_byte(a[0].type,scope,actual[0],h->ordinal,false,!writable)||
           a[1].pack||a[1].type||!loan_extent_expr(a[1].expression,h))return false;
        // Equal dependent return expressions can be interned. Both written
        // forms must stand on their own. The cached placeholder may point
        // to the previous checked expression only for identical parameters.
        const auto* slot=sequence_placeholder(actual[1],a[1].expression,scope);
        if(!slot) {
            if(local||!writable||!loan_.expression||!loan_.expression_head||
               !sequence_placeholder(actual[1],loan_.expression,loan_.expression_head->parameters[0]->owner))
                return false;
            for(unsigned i=0;i<2;++i)
                if(h->parameters[i]->canonical!=loan_.expression_head->parameters[i]->canonical)return false;
        }
        if(!writable&&!local) {
            loan_.expression=a[1].expression;
            loan_.expression_head=h;
        }
        return loan_request(form,n->last().location,false);
    }
    bool loan_bytes_body(const FunctionEntity* f,const FunctionDecl& d,LoanId argument,bool writable) {
        const auto* block=f->scope->children;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->directives||
           block->children||block->next_sibling||!block->bindings||block->bindings->next)return false;
        const auto& body=d.body;
        if(f->body!=&body||!body.body||body.ctor_initializer||body.try_block||body.reserved_call||
           body.body->function_body_syntax!=kOrdinaryReturn||body.body->items.size!=2)return false;
        const auto& rows=body.body->items;
        const auto* a=static_cast<const AliasDecl*>(iterator_declaration(rows[0],DeclKind::Alias));
        const auto* b=block->bindings;
        if(!a||a->attributes||a->declared!=b||!b->name||b->name!=a->name||!b->dependent||b->kind!=BindingKind::TypeAlias||
           b->declared_in!=block||b->introduced_by_using||b->hidden||b->invisible||b->aligned_alias||!b->entity||
           b->entity->kind!=EntityKind::Typedef||b->entity->owner!=block||!same_type(b->type,b->entity->type)||
           graph_.names.find(f->scope,b->name)||graph_.names.find(f->template_parameters,b->name)||
           !loan_representation(f,transform_name(a->type),b->type,writable,true))return false;
        const auto* build=loan_cast(inert_return(rows[1]));
        if(!build||!view_named(build->type[0],a->name)||
           !loan_read(build->arguments[1],argument,loan_.byte_length))return false;
        const auto* e=build->arguments[0];
        if(!e||e->facts||e->kind!=ExprKind::Cast)return false;
        const auto& cast=static_cast<const CastExpr&>(*e);
        return cast.cast==TokenKind::KW_REINTERPET_CAST&&loan_read(cast.operand,argument,loan_.data)&&
            loan_byte(cast.type,block,nullptr,f->definition_ordinal,true,!writable);
    }
    bool loan_bytes(const TemplateDecl& td,const Scope* owner) {
        if(loan_.guides!=6||loan_.projections>=2)return false;
        const bool writable=loan_.projections==1;
        const auto& d=static_cast<const FunctionDecl&>(*td.declaration);
        const auto* b=d.declared;
        const auto* f=function(b);
        if(!f||!f->templated||f->is_constexpr||f->is_consteval||f->member||f->instantiated||f->primary||
           PatternOf(f)||ArgumentsOf(f)||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           f->instantiation!=FactState::NotStarted||!f->defined||f->unanalyzed_body||f->definition_location!=d.location+1||
           f->inline_member||f->is_inline||f->deleted||f->used||f->definition_demanded||f->demand_node||f->demands||
           f->last_demand||f->constraint_predicate||f->odr_use_observations||graph_.throw_specification(f)||
           f->internal_linkage||f->c_linkage||f->builtin!=BuiltinFunction::None||!explicit_abi_supported(f)||
           f->owner!=owner||!f->name||b->name!=f->name||b->kind!=BindingKind::Function||b->declared_in!=owner||
           b->introduced_by_using||b->hidden||b->invisible||!same_type(b->type,f->type)||f->is_operator||
           f->default_arguments||f->demand_mark||!f->nothrow||!f->exception_spec||f->noexcept_pending||f->contracts||
           f->explicit_object||!f->definition_ordinal||f->definition_ordinal!=b->ordinal||d.attributes||
           !f->scope||f->scope->parent!=f->template_parameters||f->scope->entity!=f||f->scope->directives)return false;
        const auto* h=HeadOf(f);
        const auto* constraint=TemplateConstraint(td);
        const ConstraintPredicate* pred=nullptr;
        if(!loan_head(td,f,LoanSource::Peer,false)||h->parameters[0]->owner!=f->template_parameters||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,pred)||bool(constraint)!=writable||
           !loan_predicate(f,pred,nullptr,constraint)||(writable&&!loan_mutable(constraint,h,h->parameters[0]->name)))
            return false;
        const auto* type=f->type;
        if(!same_type(f->signature,type)||type->kind!=TypeKind::Function||type->cv||type->function_cv||type->variadic||
           type->param_count!=1||!type->params||!checked_type(type->params[0])||
           type->params[0]->kind!=TypeKind::Class||type->params[0]->cv||
           !iterator_name(d.declarator,true)||!expected_param_name(d.declarator->name,f->name)||
           d.specifiers.size!=1||d.specifiers[0].kind!=DeclSpecKind::Name)return false;
        const auto& suffix=d.declarator->suffixes[0];
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand||
           suffix.qualifiers[0].noexcept_operand||!f->parameters||f->parameters!=suffix.parameters||
           f->parameters->ellipsis||f->parameters->has_defaults||f->parameters->parameters.size!=1)return false;
        const auto* arg=f->parameters->parameters[0];
        const auto* param=f->scope->bindings;
        if(!arg||arg->explicit_object||arg->default_argument||!iterator_name(arg->declarator,false)||
           arg->specifiers.size!=1||arg->specifiers[0].kind!=DeclSpecKind::Name||!param||!param->name||param->next||
           !expected_param_name(arg->declarator->name,param->name)||!exchange_parameter(f->scope,param,param->name,type->params[0])||
           graph_.names.find(f->template_parameters,param->name)||param->name==loan_.sentinel||
           !loan_fixed_form(ClassOf(type->params[0]),loan_.primary,arg->specifiers[0].name,h,true))return false;
        if(!loan_representation(f,d.specifiers[0].name,type->element,writable,false))return false;
        if(!loan_bytes_body(f,d,param->name,writable))return false;
        ++loan_.projections;
        return loan_.methods.insert(f).second;
    }

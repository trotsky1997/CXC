// SPDX-License-Identifier: Apache-2.0
// Only reference-capturing projections over mutable auto& parameters.
// Their bodies have one expression and cannot capture a different local
// or escape the matching operation's direct call.
    const Expr* algorithm_local(const Stmt* stmt,const RangeOperation& op,const Identifier*& name) {
        const auto* d=static_cast<const SimpleDecl*>(iterator_declaration(stmt,DeclKind::Simple));
        if(!d||d->decomposition||d->attributes||d->declarators.size!=1||d->specifiers.size!=1||
           !search_word(d->specifiers[0],TokenKind::KW_AUTO))return nullptr;
        const auto& x=d->declarators[0];
        const auto* init=x.initializer;
        const auto* b=x.declared;
        if(!iterator_name(x.declarator,false)||!init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||
           !init->expression||init->expression->facts||!b||!b->dependent||b->kind!=BindingKind::Variable||
           !b->entity||b->entity->kind!=EntityKind::Variable||b->declared_in!=op.block||
           !expected_param_name(x.declarator->name,b->name)||!checked_type(b->type)||
           b->type->kind!=TypeKind::TemplateParameter||b->type->cv||graph_.names.find(op.f->scope,b->name)||
           graph_.names.find(op.f->template_parameters,b->name))return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* slot=graph_.names.find(op.block,b->name);
        if(!slot||slot->value!=b||slot->type||v->name!=b->name||!same_type(v->type,b->type)||
           v->owner!=b->declared_in||v->is_static||v->is_extern||v->is_thread_local||v->is_constexpr||
           v->member||v->structured_binding||v->constructor||v->alignment_request||v->c_scope_cleanup)return nullptr;
        name=b->name;
        return init->expression;
    }
    const Expr* algorithm_projected(const Expr* e,const RangeOperation& op,const Identifier* target) {
        const auto* call=loan_call(e,2);
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!endpoint_qualified(n,op.block,access_.detail,op.head->ordinal,0)||
           n->last().identifier!=alg_.project[0]->name||!iterator_id(call->arguments[0],target))return nullptr;
        return call->arguments[1];
    }
    bool algorithm_lambda(const Expr* expr,const RangeOperation& op) {
        if(!expr||expr->kind!=ExprKind::Lambda||expr->facts)return false;
        const auto& e=static_cast<const LambdaExpr&>(*expr);
        const bool sorting=op.phase==Algorithm::Sort;
        const unsigned count=1+unsigned(sorting);
        if(!e.has_default||!e.has_declarator||e.capture_default!=TokenKind::OP_AMP||!e.captures.empty()||
           e.is_mutable||e.is_constexpr||e.is_consteval||e.has_noexcept||e.has_throw||e.noexcept_operand||
           e.explicit_template_parameter_count||!e.throw_types.empty()||e.attributes||!e.parameters||
           e.parameters->parameters.size!=count||e.parameters->ellipsis||e.parameters->has_defaults||
           e.constraints||!e.generic_parameters||!e.template_parameters||e.pattern_parameters||
           !e.parameter_packs.empty()||e.generic_parameters->parameters.size!=count||
           e.template_parameters->parameters.size!=count||bool(e.trailing)!=op.transform()||
           !e.body||e.body->items.size!=1)return false;
        if(e.trailing&&(e.trailing->specifiers.size!=1||e.trailing->specifiers[0].kind!=DeclSpecKind::DecltypeAuto||
           !selector_empty_declarator(e.trailing->declarator)))return false;
        const Identifier* args[2]={};
        for(unsigned i=0;i<count;++i) {
            const auto* p=e.parameters->parameters[i];
            const auto* h=e.template_parameters->parameters[i];
            const auto* g=e.generic_parameters->parameters[i];
            if(!p||!g||!h||p->explicit_object||p->default_argument||p->specifiers.size!=1||
               !search_word(p->specifiers[0],TokenKind::KW_AUTO)||
               !cast_reference_declarator(p->declarator,TokenKind::OP_AMP,false,false)||
               h->kind!=TemplateParameterKind::Type||h->pack||h->default_type||h->default_value||
               g->declarator!=p->declarator||g->specifiers.size!=1||!view_named(g->specifiers[0],h->name))return false;
            const auto* name=p->declarator->name->last().identifier;
            if(!name||name==access_.detail->entity->name||name==args[0]||graph_.names.find(op.block,name)||
               graph_.names.find(op.f->scope,name)||graph_.names.find(op.f->template_parameters,name))return false;
            args[i]=name;
        }
        const auto* body=inert_return(e.body->items[0]);
        const auto projected=[&](const Expr* value,unsigned which) {
            return iterator_id(algorithm_projected(value,op,op.projection()),args[which]);
        };
        if(sorting) {
            const auto* call=loan_call(body,2);
            return call&&iterator_id(call->callee,op.names[1])&&projected(call->arguments[0],0)&&
                projected(call->arguments[1],1);
        }
        if(op.phase==Algorithm::Find||op.phase==Algorithm::Count) {
            const auto* eq=iterator_binary(body,TokenKind::OP_EQ);
            return eq&&projected(eq->left,0)&&iterator_id(eq->right,op.names[1]);
        }
        return projected(algorithm_projected(body,op,op.names[op.transform()?2:1]),0);
    }
    bool algorithm_endpoint(const RangeOperation& op,const Expr* e,unsigned side) {
        const auto* call=loan_call(e,1);
        const auto* target=access_.operations[side];
        return call&&iterator_id(call->callee,target->name)&&iterator_id(call->arguments[0],op.names[0])&&
            element_lookup(op.block,target->owner,target->name,e->location,op.head->ordinal);
    }
    const Expr* algorithm_chosen(const RangeOperation& op,const Expr* e) {
        const auto* call=loan_call(e,1);
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !sequence_id(n->last(),alg_.choose,1)||
           !selector_written_type_arg(n->last().arguments[0],op.head->parameters[0]->name)||
           !element_lookup(op.block,access_.detail,alg_.choose->name,n->location,op.head->ordinal))return nullptr;
        return call->arguments[0];
    }
    bool algorithm_body(RangeOperation& op) {
        const auto& body=op.f->body->body->items;
        const bool mutate=op.phase==Algorithm::Sort||op.phase==Algorithm::Reverse;
        const bool projection=op.phase!=Algorithm::Reverse;
        const bool last=mutate||op.transform();
        const unsigned locals=unsigned(projection)+unsigned(last)+unsigned(op.transform());
        if(body.size!=locals+unsigned(mutate)+1)return false;
        unsigned i=0;
        if(projection&&!algorithm_lambda(algorithm_local(body[i++],op,op.lambda),op))return false;
        if(last&&!algorithm_endpoint(op,algorithm_local(body[i++],op,op.end),1))return false;
        if(op.transform()&&!iterator_id(algorithm_chosen(op,algorithm_local(body[i++],op,op.input)),op.end))return false;
        const auto* b=op.block->bindings;
        for(unsigned j=0;j<locals;++j) {
            if(!b||(b->name!=op.lambda&&b->name!=op.end&&b->name!=op.input))return false;
            b=b->next;
        }
        if(b)return false;
        if(op.phase==Algorithm::Test)return algorithm_branches(op,body[i]);
        if(mutate&&!algorithm_target(op,iterator_statement(body[i++]),op.index()))return false;
        const auto* result=inert_return(body[i]);
        if(op.transform())return algorithm_transform(op,result);
        if(op.phase==Algorithm::Count)return algorithm_target(op,result,op.index());
        const auto* selected=algorithm_chosen(op,result);
        return mutate?iterator_id(selected,op.end):algorithm_target(op,selected,op.index());
    }

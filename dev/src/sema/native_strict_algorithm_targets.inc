// SPDX-License-Identifier: Apache-2.0
// Each direct namespace-qualified call must lead to a previously proven
// primitive. No invocation, ADL completion or default substitution follows.
    bool algorithm_quantifier(const FunctionEntity* f,unsigned i) {
        const auto& body=f->body->body->items;
        if(!pair_bool(f->type->element)||body.size!=2||!body[0]||body[0]->kind!=StmtKind::For||
           !inert_bool_literal(inert_return(body[1]),i!=3))return false;
        const auto* branch=search_if(static_cast<const ForStmt*>(body[0])->body);
        if(!branch||!inert_bool_literal(inert_return(branch->then_branch),i==3))return false;
        const auto* e=branch->condition.expression;
        const auto* call=loan_call(i==4?record_negated(e):e,1);
        const auto* first=f->scope->bindings;
        return call&&first&&first->next&&first->next->next&&iterator_id(call->callee,first->next->next->name)&&
            iterator_id(endpoint_indirect(call->arguments[0]),first->name);
    }
    bool algorithm_primitive(const FunctionEntity* f,unsigned i) {
        const auto* h=HeadOf(f);
        const auto* t=f->type;
        if(!h||!h->parameters||h->count!=(i==7?1u:i==8?3u:2u)||!f->scope||!f->body||!f->body->body||
           !t||t->param_count!=(i==7?2u:i==8?4u:3u)||!t->params||f->default_arguments||
           !same_type(t->params[0],h->parameters[0]->type)||!same_type(t->params[1],t->params[0]))return false;
        for(unsigned j=2;j<t->param_count;++j)
            if(!same_type(t->params[j],h->parameters[j-1]->type))return false;
        const auto& body=f->body->body->items;
        if(i<=1) {
            if(body.size!=2||!body[0]||body[0]->kind!=StmtKind::For||!same_type(t->element,t->params[0]))return false;
            const auto* branch=search_if(static_cast<const ForStmt*>(body[0])->body);
            const auto* call=branch?loan_call(branch->condition.expression,1):nullptr;
            const auto* first=f->scope->bindings;
            return call&&first&&first->next&&first->next->next&&iterator_id(call->callee,first->next->next->name)&&
                iterator_id(endpoint_indirect(call->arguments[0]),first->name)&&
                iterator_id(inert_return(branch->then_branch),first->name)&&iterator_id(inert_return(body[1]),first->next->name);
        }
        if(i==2)return body.size==3&&body[1]&&body[1]->kind==StmtKind::For&&
            t->element->kind==TypeKind::TemplateParameter;
        if(i<6)return algorithm_quantifier(f,i);
        if(i==6)return IsVoid(t->element)&&body.size==4&&body[0]&&body[0]->kind==StmtKind::If&&
            body[3]&&body[3]->kind==StmtKind::While;
        if(i==7)return IsVoid(t->element)&&body.size==1&&body[0]&&body[0]->kind==StmtKind::While;
        return same_type(t->element,t->params[2])&&body.size==2&&body[0]&&body[0]->kind==StmtKind::For;
    }
    bool algorithm_target(const RangeOperation& op,const Expr* expr,unsigned i) {
        const unsigned count=i==7?2:i==8?4:3;
        const auto* call=loan_call(expr,count);
        const auto* n=call?expected_id(call->callee):nullptr;
        const auto* owner=loan_.primary?loan_.primary->owner:nullptr;
        const auto limit=op.f->definition_ordinal;
        if(!element_namespace(op.block,n,owner,1,1,limit)||!invoke_component(n->last(),0)||
           !algorithm_endpoint(op,call->arguments[0],0)||
           (i<6?!algorithm_endpoint(op,call->arguments[1],1):!iterator_id(call->arguments[1],op.end))||
           (i!=7&&!iterator_id(call->arguments[count-1],op.lambda)))return false;
        if(i==8&&!algorithm_move(op,call->arguments[2]))return false;
        const auto* e=graph_.names.find(owner,n->last().identifier);
        if(!e||e->type||alg_.calls[i])return false;
        for(auto* node=e->functions;node;node=node->next) {
            const auto* b=node->binding;
            const auto* f=function(b);
            if(!step(expr->location)||!f||!b->ordinal||b->ordinal>=limit||!b->introduced_by_using||b->hidden||
               b->invisible||b->declared_in!=owner||f->name!=n->last().identifier||!range_.selected(f)||
               !same_type(f->type,b->type)||f->member||f->instantiated||!f->templated)return false;
            if(f->type->param_count!=count)continue;
            if(alg_.calls[i]||!algorithm_primitive(f,i))return false;
            alg_.calls[i]=f;
        }
        return alg_.calls[i]&&(i!=1||alg_.calls[0]==alg_.calls[1]);
    }
    bool algorithm_move(const RangeOperation& op,const Expr* e) {
        const auto* call=loan_call(e,1);
        const auto* n=call?expected_id(call->callee):nullptr;
        const auto* owner=loan_.primary?loan_.primary->owner:nullptr;
        if(!element_namespace(op.block,n,owner,1,1,op.head->ordinal)||!invoke_component(n->last(),0)||
           !iterator_id(call->arguments[0],op.names[1]))return false;
        const auto* table=graph_.names.find(owner,n->last().identifier);
        unsigned seen=0;
        for(const auto* x=table?table->functions:nullptr;x;x=x->next) {
            const auto* b=x->binding;
            const auto* f=function(b);
            if(!step(e->location)||!f||!b->introduced_by_using||b->declared_in!=owner||b->ordinal>=op.head->ordinal||
               b->hidden||b->invisible||f->name!=n->last().identifier||!same_type(b->type,f->type))return false;
            if(range_.selected(f)&&f->type->param_count==3)continue;
            const auto it=inert_functions_.find(f);
            if(it==inert_functions_.end()||it->second.role!=InertRole::RemoveReference)return false;
            ++seen;
        }
        return seen==1;
    }
    bool algorithm_transform(const RangeOperation& op,const Expr* expr) {
        const auto* list=algorithm_build(expr);
        const auto* n=list?static_cast<const FunctionalCastExpr*>(expr)->type[0].name:nullptr;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !sequence_id(n->last(),alg_.alias,2)||
           !element_lookup(op.block,access_.owner,alg_.alias->name,n->location,op.head->ordinal)||
           list->elements.size!=2||!iterator_id(list->elements[0],op.input)||
           !algorithm_target(op,list->elements[1],8))return false;
        const auto& args=n->last().arguments;
        const auto* output=op.head->parameters[1];
        const auto* t=args[0].type;
        if(!selector_written_type_arg(args[1],output->name)||args[0].pack||args[0].expression||!t||
           t->specifiers.size!=1||t->specifiers[0].kind!=DeclSpecKind::Decltype||
           !selector_empty_declarator(t->declarator)||!iterator_id(t->specifiers[0].operand,op.input))return false;
        const auto* type=NativeStrictTemplateAudit::algorithm_alias_form(analyzer_,alg_.alias,alg_.output,
                                                                         output->type->canonical,budget_);
        const auto* form=type?ClassOf(type):nullptr;
        const Scope* lexical=nullptr;
        return form&&record_form_identity(alg_.output,form,false)&&
            endpoint_decltype(form->templ->arguments[0],t,lexical)==t->specifiers[0].operand&&lexical==op.block&&
            record_formations_.emplace(form,0).second;
    }

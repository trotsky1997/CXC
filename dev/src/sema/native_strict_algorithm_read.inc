// SPDX-License-Identifier: Apache-2.0
// Linked cursors and common pointers share only endpoint identity,
// equality of endpoint types and the guarded lifetime choice. Reuse of
// a dependent predicate requires one additional cache hit at that key.
    bool algorithm_readable(const TemplateDecl& t) {
        using K=TokenKind;
        const auto& d=static_cast<const ConceptDecl&>(*t.declaration);
        const auto* c=local_concept(access_.detail,d.name);
        if(!c||c->definition!=d.constraint||c->location!=d.location||!probe_head(t,c->head,c->parameters,c->owner)||
           !isolated_at(c->owner,c->head->ordinal))return false;
        const auto* p=c->head->parameters[0];
        const auto* test=iterator_binary(c->definition,K::OP_LAND);
        const auto* position=test?iterator_binary(test->left,K::OP_LAND):nullptr;
        const auto* same=position?iterator_binary(position->left,K::OP_LAND):nullptr;
        const auto* r=same?endpoint_requires(same->left,1,3):nullptr;
        const auto* id=endpoint_subject(r,p);
        const auto* it=access_.projections[0];
        const auto* last=access_.projections[1];
        if(!id||!endpoint_expr(r->requirements[0].expression,c,id,0)||!endpoint_expr(r->requirements[1].expression,c,id,1)||
           !endpoint_expr(endpoint_indirect(r->requirements[2].expression),c,id,0)||
           !endpoint_type_use(endpoint_type(same->right),it,p)||!endpoint_type_use(endpoint_type(same->right,1),last,p)||
           !access_check(same->right,p->owner,RangeTest::Same,it->type,last->type,true))return false;
        const auto* cursor=endpoint_requires(position->right,1,2);
        const auto* param=cursor?cursor->parameters->parameters[0]:nullptr;
        if(!param||param->explicit_object||param->default_argument||param->specifiers.size!=1||
           param->specifiers[0].kind!=DeclSpecKind::Name||!endpoint_component(param->specifiers[0].name,it,p)||
           !cast_reference_declarator(param->declarator,K::OP_AMP,false,false))return false;
        const auto* i=param->declarator->name->last().identifier;
        const auto* inc=slot_unary(cursor->requirements[0].expression,K::OP_INC);
        const auto* different=iterator_binary(cursor->requirements[1].expression,K::OP_NE);
        if(!i||i==p->name||!iterator_id(inc,i)||!different||!iterator_id(different->left,i)||
           !iterator_id(different->right,i))return false;
        const Type* actual=nullptr;
        const auto* deref=access_query_operand(endpoint_type(test->right),c,actual);
        const auto* arg=endpoint_operand(endpoint_indirect(deref),p->owner,c->head->ordinal);
        if(!arg||arg->specifiers.size!=1||arg->specifiers[0].kind!=DeclSpecKind::Name||
           !endpoint_component(arg->specifiers[0].name,it,p)||!cast_reference_declarator(arg->declarator,K::OP_AMP,true,false)||
           !access_check(test->right,p->owner,RangeTest::Lvalue,actual)||!concepts_.identities.insert(c).second)return false;
        alg_.readable=c;
        ++alg_.next;
        ++out_.lookup_identity_checks;
        return true;
    }
    static const IfStmt* algorithm_if(const Stmt* stmt) {
        if(!stmt||stmt->kind!=StmtKind::If)return nullptr;
        const auto* q=static_cast<const IfStmt*>(stmt);
        return q->is_constexpr&&!q->constexpr_value&&q->consteval_kind==IfStmt::Consteval::None&&
            !q->condition.declaration&&q->condition.expression&&q->then_branch&&q->else_branch?q:nullptr;
    }
    static const BracedInitList* algorithm_build(const Expr* e) {
        if(!e||e->facts||e->adl_only||e->kind!=ExprKind::FunctionalCast)return nullptr;
        const auto* x=static_cast<const FunctionalCastExpr*>(e);
        const auto* list=x->braced;
        if(!list||x->compound_type||x->compound_storage||x->compound_static||x->compound_static_copy||
           x->type.size!=1||x->type[0].kind!=DeclSpecKind::Name||!x->arguments.empty()||list->trailing_comma||
           list->has_c_designators||list->designators||!list->c_designators.empty()||list->union_member||
           list->result_source)return nullptr;
        return list;
    }
    bool algorithm_branch_scopes(const Scope* owner,unsigned depth=0) {
        if(!owner||owner->kind!=ScopeKind::Block||depth>8)return false;
        for(const auto* child=owner->children;child;child=child->next_sibling)
            if(!step(UINT32_MAX)||child->parent!=owner||child->directives||child->bindings||
               !algorithm_branch_scopes(child,depth+1))return false;
        return true;
    }
    bool algorithm_choice(const FunctionEntity* f,const Declarator* d,const Stmt* stmt) {
        const auto* h=HeadOf(f);
        const auto* arg=f->parameters->parameters[0];
        const auto* scope=f->scope;
        const auto* q=algorithm_if(stmt);
        const auto* b=scope->bindings;
        if(!q||!b||!algorithm_branch_scopes(scope->children)||b->next||!arg||arg->specifiers.size!=1||!view_named(arg->specifiers[0],h->parameters[1]->name)||
           !probe_name(arg->declarator,b,scope,false)||arg->explicit_object||arg->default_argument||
           !iterator_name(d,true)||!d->suffixes[0].qualifiers.empty()||f->templ->trailing_result||
           !same_type(f->type->params[0],h->parameters[1]->type)||f->type->element!=analyzer_.auto_placeholder()||
           !exchange_parameter(scope,b,b->name,f->type->params[0])||
           !endpoint_borrow(q->condition.expression,h->parameters[0],true)||
           !iterator_id(inert_return(q->then_branch),b->name))return false;
        const auto* e=inert_return(q->else_branch);
        const auto* zero=algorithm_build(e);
        if(!zero||!zero->elements.empty()||
           !view_named(static_cast<const FunctionalCastExpr*>(e)->type[0],alg_.empty->name)||
           !element_lookup(scope->children,access_.owner,alg_.empty->name,e->location,f->definition_ordinal))return false;
        alg_.choose=f;
        return true;
    }

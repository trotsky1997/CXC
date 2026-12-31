// SPDX-License-Identifier: Apache-2.0
// The fallback size expression tests equality before subtraction. Both
// operands have to be the exact locals initialized from this argument.
    const Binding* access_position(const Stmt* stmt,const FunctionEntity* f,const Identifier* name,unsigned side) {
        const auto* d=static_cast<const SimpleDecl*>(iterator_declaration(stmt,DeclKind::Simple));
        if(!d||d->decomposition||d->attributes||d->declarators.size!=1||d->specifiers.size!=2||
           !search_word(d->specifiers[0],TokenKind::KW_CONST)||!search_word(d->specifiers[1],TokenKind::KW_AUTO))
            return nullptr;
        const auto& x=d->declarators[0];
        const auto* init=x.initializer;
        const auto* b=x.declared;
        if(!iterator_name(x.declarator,false)||!init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||
           !b||!b->dependent||b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
           b->declared_in!=f->scope->children||!expected_param_name(x.declarator->name,b->name)||b->name==name||
           !checked_type(b->type)||!iterator_id(endpoint_argument(init->expression,b->declared_in,
               HeadOf(f)->ordinal,side),name))return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* slot=graph_.names.find(b->declared_in,b->name);
        if(!slot||slot->value!=b||slot->type||v->name!=b->name||!same_type(v->type,b->type)||
           v->owner!=b->declared_in||v->is_static||v->is_extern||v->is_thread_local||v->is_constexpr||
           v->member||v->structured_binding||v->constructor||v->alignment_request||v->c_scope_cleanup)return nullptr;
        return b;
    }
    bool access_distance(const FunctionEntity* f,const Expr* cond,const Identifier* argument) {
        using K=TokenKind;
        const auto* both=iterator_binary(cond,K::OP_LAND);
        const auto limit=HeadOf(f)->ordinal;
        const auto& body=f->body->body->items;
        const auto* scope=f->scope->children;
        if(!both||!iterator_id(endpoint_argument(endpoint_noexcept(both->left),f->scope,limit,0),argument)||
           !iterator_id(endpoint_argument(endpoint_noexcept(both->right),f->scope,limit,1),argument)||
           scope->children||body.size!=3)return false;
        const auto* first=access_position(body[0],f,argument,0);
        const auto* last=access_position(body[1],f,argument,1);
        if(!first||!last||first->name==last->name||!scope->bindings||!scope->bindings->next||
           scope->bindings->next->next)return false;
        const auto* e=inert_return(body[2]);
        if(!e||e->facts||e->kind!=ExprKind::Conditional)return false;
        const auto& test=static_cast<const ConditionalExpr&>(*e);
        const auto* eq=iterator_binary(test.condition,K::OP_EQ);
        const auto* other=test.else_expr;
        if(!eq||!iterator_id(eq->left,first->name)||!iterator_id(eq->right,last->name)||
           !iterator_literal(test.then_expr,"0")||!other||other->facts||other->kind!=ExprKind::Cast)return false;
        const auto& cast=static_cast<const CastExpr&>(*other);
        const auto* sub=iterator_binary(cast.operand,K::OP_MINUS);
        return cast.cast==K::KW_STATIC_CAST&&expected_param_name(invocation_name(cast.type),views_.width_name)&&
            element_lookup(scope,loan_.primary->owner,views_.width_name,other->location,limit)&&sub&&
            iterator_id(sub->left,last->name)&&iterator_id(sub->right,first->name);
    }

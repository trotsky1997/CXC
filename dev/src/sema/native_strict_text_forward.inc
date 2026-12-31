// SPDX-License-Identifier: Apache-2.0
// A direct consumer of the checked enum table can declare a constant
// selector and/or relay a single parameter. Neither function may escape.
    struct QueryForward {
        const FunctionEntity *ordinal=nullptr,*forward=nullptr,*target=nullptr;
        const Expr* call=nullptr;
    } forward_query_;
    bool query_forward(const FunctionDecl& d,const FunctionEntity* f,const Scope* scope) {
        using A=QueryAtom;
        const auto* result=d.body.body&&d.body.body->items.size==1?inert_return(d.body.body->items[0]):nullptr;
        const auto& q=writer_selected(result)==query_switch_.f?query_switch_:query_index_;
        const auto* key=q.key;
        if(!q.f||!key||scope==key->owner||scope==graph_.global||!key->name||
           !dormant_query_declaration(d,f,scope,1,true)||f->demand_node||f->definition_demanded||
           f->odr_use_observations||!explicit_abi_supported(f)||d.body.body->items.size!=1||
           !isolated_at(scope,0)||!f->scope||f->scope->directives)return false;
        const auto* entry=graph_.names.find(scope,key->name);
        const auto* b=entry?entry->type:nullptr;
        if(!b||entry->functions||entry->value||b->entity!=key||!b->introduced_by_using||
           b->declared_in!=scope||b->hidden||b->invisible||!binding_identity(b)||
           !b->ordinal||b->ordinal>=d.declared->ordinal||!same_type(b->type,key->type))return false;
        const auto* sig=f->type->canonical;
        const auto* decl=d.declarator;
        auto& relay=forward_query_;
        if(!sig->param_count) {
            if(relay.ordinal||!decl->pointers.empty()||f->scope->bindings||
               !same_type(sig->element,key->type)||d.specifiers.size!=2||
               !search_word(d.specifiers[0],TokenKind::KW_INLINE)||d.specifiers[1].kind!=DeclSpecKind::Name||
               !expected_param_name(d.specifiers[1].name,key->name)||!result||!result->facts||
               !query_label(q,result,true,result->facts->value))return false;
            relay.ordinal=f;
            return true;
        }
        const auto* line=f->scope->bindings;
        const auto* p=f->parameters->parameters[0];
        const auto* w=p?p->declarator:nullptr;
        if(relay.forward||!line||line->next||!p||p->explicit_object||p->default_argument||
           !w||!search_scalar_declarator(w)||!plain_name(w->name)||w->name->qualified()||
           !search_specifiers(d.specifiers,SearchType::Read,true)||
           !cast_reference_declarator(decl,TokenKind::OP_STAR,false,true)||
           !same_type(sig->element,q.f->type->element)||!same_type(sig->params[0],key->type)||
           !exchange_parameter(f->scope,line,w->name->last().identifier,key->type)||!binding_identity(line)||
           p->specifiers.size!=1||p->specifiers[0].kind!=DeclSpecKind::Name||
           !expected_param_name(p->specifiers[0].name,key->name)||
           !query_node(q,result,ExprKind::Call,A::Read,A::Read,true,q.f))return false;
        const auto* call=static_cast<const CallExpr*>(result);
        const auto* id=call->callee;
        const auto* n=expected_id(id);
        if(!n||!id->facts||id->facts->entity!=q.f||id->facts->flags||id->facts->conversion||
           id->facts->category!=ValueCategory::LValue||!same_type(id->facts->type,q.f->type)||
           !plain_name(n)||n->components.size!=2||n->last().identifier!=q.f->name||
           !element_namespace(f->scope,n,q.f->owner,1)||!query_lookup(q.f->owner,q.f,false)||
           writer_selected(call)!=q.f||call->arguments.size!=1||
           !query_name(q,call->arguments[0],line->entity,A::Enum,A::Enum,true))return false;
        relay.forward=f;relay.target=q.f;relay.call=call;
        return true;
    }
    bool query_forward_edges() {
        const auto* g=forward_query_.target;
        const auto* f=forward_query_.forward;
        const auto* uses=analyzer_.native_function_uses();
        if(!g||!f||!uses||uses->size()>budget_||!g->demand_node||g->odr_use_observations!=1||
           g->definition_demanded||definitions_.contains(g)||definitions_.contains(f))return false;
        budget_-=uses->size();
        unsigned edges=0,roots=0;
        for(const auto& u:*uses) {
            if(u.target!=g&&u.caller!=f)continue;
            if(!u.call||u.caller!=f||u.target!=g||u.expression!=forward_query_.call||edges++)return false;
        }
        for(auto* root=graph_.root_demands;root;root=root->next) {
            if(!step(UINT32_MAX))return false;
            if(root->function==g&&(!root->call||root!=g->demand_node||roots++))return false;
        }
        return roots==1&&edges==1;
    }

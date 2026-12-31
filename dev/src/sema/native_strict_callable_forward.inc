// SPDX-License-Identifier: Apache-2.0
// Match the elaborated decltype and body twice. Their prototype and
// definition scopes have distinct parameter bindings. A pack is accepted
// only as an expansion of the corresponding checked forwarding operand.
    enum class CallableShape { Less, Equal, Invoke, ThroughReference };
    struct CallableBody {
        const FunctionEntity* f;
        const TemplateHead* h;
        const Scope* owner;
        CallableShape mode;
        const Identifier* names[2]={};
        bool reference() const { return mode==CallableShape::ThroughReference; }
        bool pack() const { return reference()||mode==CallableShape::Invoke; }
    };
    bool callable_argument(CallableBody& a,const Scope* proto,unsigned i,const Binding* b,const Binding* formal) {
        const auto* p=a.h->parameters[i];
        const auto* x=a.f->parameters->parameters[i];
        const auto* type=a.f->type->params[i];
        const auto* q=x?x->declarator:nullptr;
        const bool expands=a.pack()&&i+1==a.h->count;
        if(!q||!plain_name(q->name)||q->name->qualified()||q->abstract||q->nested||q->attributes||
           q->c_nested_type_attributes||q->c_prototype_star||q->pointers.size!=1||!q->suffixes.empty()||
           q->pack!=(expands?PackPosition::BeforeName:PackPosition::None)||x->default_argument||x->explicit_object||
           x->specifiers.size!=1||!view_named(x->specifiers[0],p->name)||!checked_type(type)||type->cv)return false;
        const auto& op=q->pointers[0];
        if(op.kind!=TokenKind::OP_LAND||op.alternative||op.atomic||op.class_name||!op.cv.empty())return false;
        if(expands&&(type->kind!=TypeKind::Expansion||!checked_type(type->element)))return false;
        const auto* ref=expands?type->element:type;
        const auto* id=q->name->last().identifier;
        if(ref->kind!=TypeKind::RValueReference||ref->cv||!same_type(ref->element,p->type)||
           !exchange_parameter(proto,formal,id,type)||!exchange_parameter(a.f->scope,b,id,type)||
           graph_.names.find(a.f->template_parameters,id))return false;
        a.names[i]=id;
        return true;
    }
    bool callable_expression(const CallableBody& a,const Scope* scope,const Expr* expr,bool prototype) {
        const auto* left=expr;
        const Expr* right=nullptr;
        if(a.pack()) {
            const auto* call=loan_call(expr,a.reference()?2:1);
            const auto* pack=call?call->arguments[a.reference()?1:0]:nullptr;
            if(!pack||pack->facts||pack->kind!=ExprKind::PackExpansion)return false;
            left=call->callee;
            right=static_cast<const PackExpansionExpr*>(pack)->pattern;
        }else {
            const auto op=a.mode==CallableShape::Less?TokenKind::OP_LT:TokenKind::OP_EQ;
            const auto* cmp=iterator_binary(expr,op);
            if(!cmp)return false;
            left=cmp->left;
            right=cmp->right;
        }
        const auto forward=[&](const Expr* e,unsigned i) {
            return record_forward(e,a.owner,scope,a.h->parameters[i]->name,a.names[i]);
        };
        const auto* ref=forward(right,a.h->count-1);
        if(!ref)return false;
        if(a.reference()) {
            const auto* call=loan_call(expr,2);
            const auto* n=expected_id(left);
            if(!element_namespace(scope,n,a.owner,2,1,a.h->ordinal)||!invoke_component(n->last(),0)||
               n->last().identifier!=callable_.invoke->name||!call)return false;
            const auto* object=call->arguments[0];
            if(!prototype) {
                const auto* get=loan_call(object,0);
                return get&&iterator_id(get->callee,callable_.getter->name);
            }
            const auto* type=callable_.reference->templ->head->parameters[0];
            const auto* dv=expected_written_declval(object,a.owner,type->name,false);
            const auto* qualified=object&&object->kind==ExprKind::Call?
                expected_id(static_cast<const CallExpr*>(object)->callee):nullptr;
            if(!dv||!element_namespace(scope,qualified,a.owner,2,1,a.h->ordinal))return false;
            const auto* slot=graph_.names.find(a.owner,dv->name);
            return slot&&slot->functions&&!slot->functions->next&&function(slot->functions->binding)==dv&&
                !slot->functions->binding->introduced_by_using&&slot->functions->binding->ordinal<a.h->ordinal;
        }
        return forward(left,0)==ref;
    }
    bool callable_forwarding(const TemplateDecl& t,const FunctionDecl& d,const Scope* owner,unsigned role) {
        const auto* f=function(d.declared);
        const auto* h=f?HeadOf(f):nullptr;
        const bool reference=role==3;
        const unsigned count=reference?1:2;
        if(!h||!t.parameters||t.parameters->parameters.size!=count||!h->ordinal||!f->template_parameters||
           f->template_parameters->directives||f->template_parameters->parent!=f->owner||
           (reference?(!h->parameters||h->count!=1||!t.parameters->parameters[0]||!t.parameters->parameters[0]->pack||
                !shape_named_pack(t,h,f->template_parameters,0)||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)):
                !shape_pattern_head(t,h,f->template_parameters,f->owner,f->owner))||
           h->trailing_pack!=(reference?0u:role==2?1u:2u)||!search_word(d.specifiers[1],TokenKind::KW_AUTO)||
           !f->templ->trailing_result||f->type->param_count!=count||f->nothrow||f->exception_spec||
           f->parameters->has_defaults||f->default_arguments||d.body.body->items.size!=1||
           f->scope->children->bindings||f->scope->children->children)return false;
        CallableBody a{f,h,owner,static_cast<CallableShape>(role)};
        const auto& q=d.declarator->suffixes[0].qualifiers;
        const unsigned pos=unsigned(f->member);
        if(q.size!=pos+1||q[pos].kind!=FunctionQualifierKind::TrailingReturn)return false;
        const Scope* proto=nullptr;
        const auto* operand=endpoint_decltype(f->type->element,q[pos].trailing,proto);
        if(!operand||!proto||proto->directives||proto->parent!=f->template_parameters)return false;
        const auto* b=f->scope->bindings;
        const auto* formal=proto->bindings;
        for(unsigned i=0;i<h->count;++i) {
            if(!callable_argument(a,proto,i,b,formal))return false;
            b=b->next;
            formal=formal->next;
        }
        return !b&&!formal&&callable_expression(a,proto,operand,true)&&
            callable_expression(a,f->scope->children,inert_return(d.body.body->items[0]),false);
    }
    bool callable_invoke(const TemplateDecl& t,const Scope* owner) {
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        const auto* h=f?HeadOf(f):nullptr;
        if(callable_.invoke||!h||h->count!=2||h->trailing_pack!=1||!f->template_parameters||
           f->owner!=owner||!probe_name(d.declarator,d.declared,owner,true)||d.attributes||d.specifiers.size!=2||
           !search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR)||!f->is_constexpr||f->is_consteval||
           !f->defined||!f->is_inline||!f->inline_member||f->member||f->deleted||f->internal_linkage||
           f->body!=&d.body||d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||!d.body.body||
           !f->templated||f->instantiated||f->primary||PatternOf(f)||ArgumentsOf(f)||f->odr_use_observations||
           f->explicit_instantiation||f->explicit_specialization||f->extern_instantiation||f->is_operator||
           f->constraint_predicate||f->noexcept_pending||f->contracts||f->templ->definition_type||!f->parameters||
           f->parameters!=d.declarator->suffixes[0].parameters||f->parameters->ellipsis||
           !f->scope||f->scope->parent!=f->template_parameters||f->scope->entity!=f||f->scope->directives||
           !f->scope->children||f->scope->children->directives||f->scope->children->next_sibling||
           !checked_type(f->type)||f->type->kind!=TypeKind::Function||!f->type->params||
           f->parameters->parameters.size!=2||f->type->variadic||!f->definition_ordinal||
           f->definition_location!=d.location+1||f->definition_ordinal!=d.declared->ordinal||
           !explicit_abi_supported(f)||!binding_identity(d.declared)||!isolated_at(owner,h->ordinal)||
           !callable_forwarding(t,d,owner,2)||!access_.methods.insert(f).second)return false;
        callable_.owner=owner;
        callable_.invoke=f;
        ++out_.lookup_identity_checks;
        return true;
    }

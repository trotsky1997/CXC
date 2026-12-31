// SPDX-License-Identifier: Apache-2.0
// A primary can be inspected without turning it into a checked body.
// Require the actual two reference-removal partials and the matching
// forwarding alias. No identity is inferred from the names of the SDK.
    static bool cast_reference_declarator(const Declarator* d,TokenKind ref,bool abstract,bool function) {
        if(!d||d->nested||d->attributes||d->pack!=PackPosition::None||d->abstract!=abstract||
           d->c_prototype_star||d->c_nested_type_attributes||d->pointers.size!=1||
           d->suffixes.size!=(function?1u:0u))return false;
        if(abstract?d->name!=nullptr:(!plain_name(d->name)||d->name->qualified()))return false;
        const auto& p=d->pointers[0];
        return p.kind==ref&&!p.alternative&&!p.class_name&&p.cv.empty()&&!p.atomic;
    }
    // Match one written type against the actual semantic signature.
    // An alias is admissible only when its dependent member argument is
    // the same canonical template parameter as the plain side.
    bool cast_referent(const Name* n,const Type* type,const TemplateParameterEntity* p,
                       const Scope* owner,const ClassEntity* transform) {
        if(!transform)return plain_name(n)&&!n->qualified()&&n->last().identifier==p->name&&
            same_type(type,p->type);
        return transform_named_alias(n,owner)==transform&&
            selector_written_type_arg(n->last().arguments[0],p->name)&&
            same_type(transform_argument(type,transform,transform_member(transform)),p->type);
    }
    bool cast_guard(const Stmt* statement,const Scope* owner,const Identifier* name,const Identifier* parameter) {
        if(!statement||statement->kind!=StmtKind::Declaration||!step(statement->location))return false;
        const auto* d=static_cast<const DeclarationStmt*>(statement)->declaration;
        if(!d||d->kind!=DeclKind::StaticAssert)return false;
        const auto& a=static_cast<const StaticAssertDecl&>(*d);
        if(a.user_defined_message||a.independent_condition||a.condition_checked||
           !a.condition||a.condition->kind!=ExprKind::Unary)return false;
        const auto& u=static_cast<const UnaryExpr&>(*a.condition);
        if(u.op!=TokenKind::OP_LNOT)return false;
        const auto* cls=reference_or_operand(u.operand,owner,name,UnaryPredicateKind::Lvalue);
        if(!cls||cls->name==name||cls->name==parameter)return false;
        const auto* entry=graph_.names.find(owner,cls->name);
        return entry&&entry->type==entry->tag&&!entry->value;
    }
    bool cast_body(const FunctionDecl& d,const FunctionEntity* f,const TemplateParameterEntity* p,
                   const Identifier* parameter,const Name* result,const ClassEntity* transform,bool guarded) {
        const auto* scope=f->scope;
        const auto* block=scope->children;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=scope||block->next_sibling||
           block->bindings||block->children||!parameter)return false;
        const auto* entry=graph_.names.find(scope,parameter);
        const auto* b=entry?entry->value:nullptr;
        if(!b||b!=scope->bindings||b->next||b->kind!=BindingKind::Parameter||!b->dependent||
           b->declared_in!=scope||b->name!=parameter||!b->entity||b->entity->kind!=EntityKind::Parameter||
           b->entity->owner!=scope||b->entity->name!=parameter||!same_type(b->type,b->entity->type)||
           !same_type(b->type,f->type->params[0]))return false;
        const auto& body=d.body;
        if(f->body!=&body||body.try_block||body.ctor_initializer||body.reserved_call||!body.body||
           body.body->items.size!=(guarded?2u:1u))return false;
        const auto& items=body.body->items;
        if(guarded&&!cast_guard(items[0],f->owner,p->name,parameter))return false;
        const auto* s=items[items.size-1];
        if(!s||s->kind!=StmtKind::Return||!step(s->location))return false;
        const auto* e=static_cast<const ValueStmt*>(s)->value;
        if(!e||e->kind!=ExprKind::Cast||e->facts)return false;
        const auto& cast=static_cast<const CastExpr&>(*e);
        const auto* target=cast.type;
        // Before instantiation these dependent expressions have no typed
        // evaluation. The only possible lookup in this empty lexical block
        // is the function's sole parameter. Never synthesize ExprFacts.
        if(cast.cast!=TokenKind::KW_STATIC_CAST||!target||target->specifiers.size!=1||
           target->specifiers[0].kind!=DeclSpecKind::Name||
           !cast_reference_declarator(target->declarator,TokenKind::OP_LAND,true,false)||
           !cast.operand||cast.operand->kind!=ExprKind::Id||cast.operand->facts||
           !unqualified_id(cast.operand,parameter))return false;
        const auto* n=target->specifiers[0].name;
        return n&&!n->components.empty()&&n->last().identifier==result->last().identifier&&
            cast_referent(n,f->type->element->element,p,f->owner,transform);
    }
    bool cast_signature(const FunctionDecl& d,const FunctionEntity* f,const TemplateParameterEntity* p) {
        const auto* t=f->type;
        if(!t||t->kind!=TypeKind::Function||t->cv||t->variadic||t->target!=target_model::Target::Linux||
           t->param_count!=1||!t->params||
           !t->params[0]||!reference(t->params[0])||t->params[0]->cv||!t->element||t->element->cv||
           t->element->kind!=TypeKind::RValueReference||!same_type(t,f->signature)||
           !checked_type(t->element)||!checked_type(t->params[0]))return false;
        const auto* fn=d.declarator;
        if(d.attributes||d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[1].kind!=DeclSpecKind::Name||
           !cast_reference_declarator(fn,TokenKind::OP_LAND,false,true)||
           fn->name->last().identifier!=f->name)return false;
        const auto& suffix=fn->suffixes[0];
        const auto* params=suffix.parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand||
           suffix.qualifiers[0].noexcept_operand||!params||params!=f->parameters||params->has_defaults||
           params->ellipsis||params->parameters.size!=1)return false;
        const auto* x=params->parameters[0];
        const bool rvalue=t->params[0]->kind==TypeKind::RValueReference;
        if(!x||x->default_argument||x->explicit_object||x->specifiers.size!=1||
           x->specifiers[0].kind!=DeclSpecKind::Name||
           !cast_reference_declarator(x->declarator,rvalue?TokenKind::OP_LAND:TokenKind::OP_AMP,false,false))return false;
        const auto* input=x->specifiers[0].name;
        const auto* output=d.specifiers[1].name;
        const auto* parameter=x->declarator->name->last().identifier;
        const bool remove=plain_name(input);
        const auto* alias=remove?output:input;
        const auto* transform=transform_named_alias(alias,f->owner);
        if(!transform||!transform_mask(transform,transform_lref|transform_rref)||(remove&&!rvalue)||
           alias->last().identifier==parameter||alias->last().identifier==p->name||
           !cast_referent(input,t->params[0]->element,p,f->owner,remove?nullptr:transform)||
           !cast_referent(output,t->element->element,p,f->owner,remove?transform:nullptr)||
           !cast_body(d,f,p,parameter,output,remove?transform:nullptr,!remove&&rvalue))return false;
        const auto role=remove?InertRole::RemoveReference:InertRole::Forward;
        return inert_functions_.emplace(f,InertPattern{role,transform}).second;
    }

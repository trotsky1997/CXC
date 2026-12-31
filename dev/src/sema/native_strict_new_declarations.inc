// SPDX-License-Identifier: Apache-2.0
// Formation only. No storage, lifetime, alignment or exception fact from
// these declarations is a runtime permission. Keep their entities out of
// enum_shapes_ and definitions_. Even a use hidden by demand deduplication
// must invalidate the observation.
    std::unordered_set<const EnumEntity*> inert_alignment_types_;
    std::unordered_set<const ClassEntity*> inert_new_tags_;
    std::unordered_set<const FunctionEntity*> inert_new_functions_;
    std::unordered_set<const FunctionEntity*> inert_new_providers_;
    std::unordered_set<const FunctionEntity*> new_overloads_;

    bool inert_alignment(const EnumDecl& d,const Scope* scope) {
        const auto* s=d.enum_specifier;
        if(!s||!s->scoped||!s->has_body||s->attributes||!s->enumerators.empty()||
           !plain_name(s->name)||s->name->qualified()||!tag_mode(scope)||!s->underlying||
           s->underlying->declarator||edition_<17)return false;
        const auto& base=s->underlying->specifiers;
        if(!(base.size==1&&base[0].kind==DeclSpecKind::Name&&plain_name(base[0].name))&&
           !(base.size==2&&search_word(base[0],TokenKind::KW_UNSIGNED)&&search_word(base[1],TokenKind::KW_LONG)))
            return false;
        const auto* name=s->name->last().identifier;
        const auto* entry=name?graph_.names.find(scope,name):nullptr;
        const auto* b=entry?entry->tag:nullptr;
        if(!b||b!=entry->type||entry->value||entry->functions||b->kind!=BindingKind::Type||
           b->key!=TokenKind::KW_ENUM||!b->scoped||b->introduced_by_using||b->hidden||b->invisible||
           b->name!=name||b->declared_in!=scope||!b->entity||b->entity->kind!=EntityKind::Enum||
           !binding_identity(b))return false;
        const auto* e=static_cast<const EnumEntity*>(b->entity);
        uint64_t size=0,align=0;
        if(e->definition!=s||e->owner!=scope||e->name!=name||!e->defined||!e->fixed||!e->scoped||
           e->definition_active||e->negative||e->templ||!e->scope||e->scope->kind!=ScopeKind::Enum||
           e->scope->entity!=e||e->scope->parent!=scope||e->scope->bindings||e->scope->directives||
           !checked_type(e->type)||e->type->kind!=TypeKind::Enum||e->type->entity!=e||e->type->cv||
           e->type->dependence==2||e->type->target!=target_model::Target::Linux||
           !wide_unsigned(e->underlying)||e->underlying->cv||e->underlying->dependence==2||
           !checked_type(e->underlying)||!analyzer_.object_layout(e->type,size,align)||size!=8||align!=8||
           !inert_alignment_types_.insert(e).second)return false;
        ++out_.enum_declaration_checks;
        return true;
    }

    static bool new_operator_name(const Name* n,const FunctionEntity* f,bool global) {
        if(!n||n->global!=global||n->components.size!=1||n->typename_keyword||n->dependent_qualifier||
           n->reflected_name)return false;
        const auto& x=n->last();
        return x.kind==NameComponentKind::Operator&&!x.template_keyword&&!x.has_arguments&&
            x.op==f->operator_token&&x.array_form==f->operator_array;
    }
    bool new_pointer(const Type* t) {
        return service_void_pointer(t,0)&&checked_type(t->element)&&t->element->dependence!=2&&
            t->element->target==target_model::Target::Linux;
    }
    bool new_dispatch(const Type* t) {
        if(t->kind!=TypeKind::LValueReference||!checked_type(t->element)||t->element->cv!=kConst||
           t->element->kind!=TypeKind::Class)return false;
        const auto* c=ClassOf(t->element);
        const auto it=dispatch_tags_.find(c);
        if(it==dispatch_tags_.end()||c->templ||!it->second.variable||
           !same_type(t->element->unqualified,c->type))return false;
        inert_new_tags_.insert(c);
        return true;
    }
    // An alias can name an observed alignment enum or dispatch type.
    // Neither is admitted to runtime type-checking through the alias.
    bool new_type_alias(const AliasDecl& d,const Scope* owner) {
        if((inert_alignment_types_.empty()&&inert_new_tags_.empty())||!tag_mode(owner)||d.attributes||
           !d.type||d.type->declarator||d.type->specifiers.size!=1||
           d.type->specifiers[0].kind!=DeclSpecKind::Name||!plain_name(d.type->specifiers[0].name))return false;
        const auto* b=d.declared;
        if(!b||!d.name||b->name!=d.name||b->kind!=BindingKind::TypeAlias||b->aligned_alias||b->hidden||
           b->invisible||b->introduced_by_using||b->declared_in!=owner||!b->entity||
           b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner)return false;
        const auto* t=b->type;
        if(!t||t->cv||t->dependence==2||!t->entity||
           !((t->kind==TypeKind::Enum&&t->entity->kind==EntityKind::Enum&&
              inert_alignment_types_.contains(static_cast<const EnumEntity*>(t->entity)))||
             (t->kind==TypeKind::Class&&inert_new_tags_.contains(ClassOf(t)))))return false;
        const auto* alias=graph_.names.find(owner,d.name);
        if(!alias||alias->type!=b||!binding_identity(b)||!same_type(t,t->entity->type))return false;
        ++out_.sdk_inert_type_alias_checks;
        ++out_.lookup_identity_checks;
        return true;
    }
    // In particular, do not admit a class-specific operator, alias, GNU
    // interposition, synthesized wrapper, template, or default argument.
    bool new_signature(const Binding* b,const FunctionEntity* f,const Declarator* d,
                       const Scope* owner,const Slice<DeclSpecifier>& specs,bool definition) {
        if(!f||!f->is_operator||(f->operator_token!=TokenKind::KW_NEW&&f->operator_token!=TokenKind::KW_DELETE)||
           !tag_mode(owner)||owner!=graph_.global||owner!=f->owner||!b||b->kind!=BindingKind::Function||
           b->entity!=f||!f->name||b->name!=f->name||b->declared_in!=owner||b->hidden||b->invisible||
           b->introduced_by_using||!binding_identity(b)||!explicit_abi_supported(f)||graph_.symbol_attributes(f)||
           !f->defined||f->implicit||f->member||f->is_static||f->c_linkage||f->internal_linkage||
           f->is_constexpr||f->is_consteval||f->inline_member||f->is_virtual||f->defaulted||f->used||
           f->always_inline||f->gnu_inline||f->unavailable||f->overloadable||f->explicit_object||
           f->templated||f->instantiated||f->primary||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->default_arguments||f->contracts||f->constraint_predicate||
           f->noexcept_pending||f->unanalyzed_body||f->last_demand||f->demands||
           f->allocation!=AllocationRole::None||f->builtin!=BuiltinFunction::None||!checked_type(f->type))
            return false;
        const auto* entry=graph_.names.find(owner,b->name);
        unsigned found=0;
        for(const auto* i=entry?entry->functions:nullptr;i;i=i->next) {
            if(!step(UINT32_MAX)||!function(i->binding))return false;
            new_overloads_.insert(function(i->binding));
            if(i->binding->entity==f&&(i->binding!=b||++found!=1))return false;
        }
        const bool alloc=f->operator_token==TokenKind::KW_NEW;
        if(!found||specs.size!=(definition?2u:1u)||!search_word(specs[definition?1:0],TokenKind::KW_VOID)||
           (definition&&!search_word(specs[0],TokenKind::KW_INLINE))||!d||d->attributes||d->abstract||
           d->nested||d->pack!=PackPosition::None||d->c_prototype_star||d->c_nested_type_attributes||
           !new_operator_name(d->name,f,false)||d->suffixes.size!=1||d->pointers.size!=(alloc?1u:0u))
            return false;
        if(alloc&&(d->pointers[0].kind!=TokenKind::OP_STAR||!d->pointers[0].cv.empty()||
                   d->pointers[0].class_name||d->pointers[0].atomic))return false;
        const auto& suffix=d->suffixes[0];
        const auto* t=f->type->canonical;
        if(suffix.kind!=DeclaratorSuffixKind::Function||!f->parameters||suffix.parameters!=f->parameters||
           f->parameters->ellipsis||f->parameters->has_defaults||t->kind!=TypeKind::Function||!t->params||
           t->function_cv||t->variadic||t->cv||t->dependence==2||t->target!=target_model::Target::Linux||
           t->param_count<2||t->param_count>3||f->parameters->parameters.size!=t->param_count||
           suffix.qualifiers.size!=(f->nothrow?1u:0u)||!checked_type(t->element))return false;
        if(f->nothrow&&(suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||
           suffix.qualifiers[0].has_operand||suffix.qualifiers[0].noexcept_operand))return false;
        for(unsigned i=0;i<t->param_count;++i) {
            const auto* p=f->parameters->parameters[i];
            const auto* a=p?p->declarator:nullptr;
            if(!p||p->explicit_object||p->default_argument||p->specifiers.empty()||p->specifiers.size>2||
               !checked_type(t->params[i])||t->params[i]->target!=t->target||t->params[i]->cv||
               t->params[i]->dependence==2)return false;
            if(a&&(a->attributes||a->nested||a->pack!=PackPosition::None||!a->suffixes.empty()||
                   a->pointers.size>1||a->c_prototype_star||a->c_nested_type_attributes))return false;
            for(const auto& spec:p->specifiers) {
                if(spec.kind==DeclSpecKind::Name&&plain_name(spec.name))continue;
                if(!search_word(spec,TokenKind::KW_CONST)&&!search_word(spec,TokenKind::KW_VOID)&&
                   !search_word(spec,TokenKind::KW_UNSIGNED)&&!search_word(spec,TokenKind::KW_LONG))return false;
            }
        }
        return alloc?(new_pointer(t->element)&&wide_unsigned(t->params[0])):
            (IsVoid(t->element)&&!t->element->cv&&new_pointer(t->params[0]));
    }
    bool deleted_new(const SimpleDecl& d,const InitDeclarator& i,const Scope* owner) {
        const auto* v=i.initializer;
        if(!v||v->kind!=InitializerKind::Delete||v->expression||!v->arguments.empty()||
           d.declarators.size!=1||d.attributes||d.decomposition)return false;
        const auto* f=function(i.declared);
        if(!new_signature(i.declared,f,i.declarator,owner,d.specifiers,false)||f->operator_token!=TokenKind::KW_NEW||
           !f->deleted||f->deletion_diagnostic||f->body||f->scope)return false;
        const auto* t=f->type->canonical;
        const auto* a=t->params[1];
        if(a->kind!=TypeKind::Enum||!a->entity||a->entity->kind!=EntityKind::Enum||
           !inert_alignment_types_.contains(static_cast<const EnumEntity*>(a->entity))||
           !same_type(a,a->entity->type)||f->nothrow!=(t->param_count==3)||
           (f->nothrow&&!new_dispatch(t->params[2])))return false;
        return inert_new_functions_.insert(f).second;
    }

    bool new_argument(const Expr* e,const Binding* b,bool returned) {
        return e&&e->kind==ExprKind::Id&&step(e->location)&&e->facts&&b->name&&
            e->facts->entity==b->entity&&!e->facts->flags&&same_type(e->facts->type,b->type)&&
            e->facts->category==(returned?ValueCategory::XValue:ValueCategory::LValue)&&
            expected_param_name(static_cast<const IdExpr*>(e)->name,b->name)&&
            pair_conversion(e,LvalueTransform::LvalueToRvalue,true);
    }
    bool null_new_result(const Expr* e,const Type* result) {
        if(!e||e->kind!=ExprKind::KeywordLiteral||!step(e->location)||!e->facts||e->facts->flags||
           static_cast<const KeywordLiteralExpr*>(e)->keyword!=TokenKind::KW_NULLPTR||
           !search_type(e->facts->type,SearchType::Null)||e->facts->category!=ValueCategory::PRValue||
           e->facts->entity)return false;
        const auto* c=e->facts->conversion;
        return pair_standard(c)&&!c->constructor&&!c->argument&&!c->rvalue_reference&&c->initialization&&
            c->first==LvalueTransform::None&&c->second==ValueConversion::NullPointer&&
            same_type(c->target,result)&&same_type(c->result,result);
    }
    bool new_forward(const FunctionEntity* wrapper,const Expr* e,const Binding* arg) {
        if(!e||e->kind!=ExprKind::Call||!step(e->location)||!e->facts||e->facts->flags!=kDirectCall||
           e->facts->category!=ValueCategory::PRValue||!e->facts->entity||
           e->facts->entity->kind!=EntityKind::Function)return false;
        const auto* f=static_cast<const FunctionEntity*>(e->facts->entity);
        const bool alloc=wrapper->operator_token==TokenKind::KW_NEW;
        const auto role=alloc?(wrapper->operator_array?AllocationRole::NewArray:AllocationRole::New):
            (wrapper->operator_array?AllocationRole::DeleteArray:AllocationRole::Delete);
        if(!f->is_operator||f->allocation!=role||f->operator_token!=wrapper->operator_token||
           f->operator_array!=wrapper->operator_array||f->owner!=graph_.global||f->defined||f->member||
           f->body||f->deleted||f->is_inline||f->used||f->internal_linkage||f->c_linkage||f->templated||
           f->instantiated||f->contracts||f->default_arguments||f->noexcept_pending||f->nothrow==alloc||
           !explicit_abi_supported(f)||graph_.symbol_attributes(f)||!checked_type(f->type))return false;
        const auto* sig=f->type->canonical;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* id=call.callee;
        if(sig->kind!=TypeKind::Function||sig->function_cv||sig->variadic||sig->param_count!=1||!sig->params||
           !same_type(sig->params[0],arg->type)||!same_type(sig->element,wrapper->type->element)||
           !same_type(e->facts->type,sig->element)||call.arguments.size!=1||!new_argument(call.arguments[0],arg,false)||
           !id||id->kind!=ExprKind::Id||!id->facts||id->facts->flags||id->facts->entity!=f||
           !same_type(id->facts->type,f->type)||id->facts->category!=ValueCategory::LValue||
           id->facts->conversion||!new_operator_name(static_cast<const IdExpr*>(id)->name,f,true)||
           (alloc?!pair_conversion(e,LvalueTransform::None,true):bool(e->facts->conversion)))return false;
        return inert_new_providers_.insert(f).second;
    }
    // No arbitrary try/catch or pointer operation. Only a pass-through
    // placement body or a direct, same-family, one-argument forwarding body.
    bool dormant_new(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        if(!new_signature(d.declared,f,d.declarator,owner,d.specifiers,true)||!f->is_inline||
           !f->nothrow||f->deleted||f->definition_location!=d.location+1||!f->scope||
           f->scope->kind!=ScopeKind::Function||f->scope->parent!=owner||f->scope->entity!=f||
           !f->body||f->body->body!=d.body.body||!d.body.body||d.attributes||d.body.ctor_initializer||
           d.body.try_block||d.body.reserved_call)return false;
        const auto* sig=f->type->canonical;
        const auto* b=f->scope->bindings;
        if(sig->param_count!=2||!b||!b->next||b->next->next)return false;
        for(unsigned i=0;i<2;++i) {
            const auto* x=i?b->next:b;
            const auto* a=f->parameters->parameters[i]->declarator;
            const auto* n=a?a->name:nullptr;
            // An unnamed parameter has an entity and an ordinal, but no lexical name entry.
            if(!binding_identity(x)||x->kind!=BindingKind::Parameter||x->declared_in!=(n?f->scope:nullptr)||
               x->entity->kind!=EntityKind::Parameter||x->entity->owner!=f->scope||
               !same_type(x->type,sig->params[i])||
               (n?(!x->name||!expected_param_name(n,x->name)||
                   !exchange_parameter(f->scope,x,x->name,sig->params[i])):bool(x->name)))return false;
        }
        const bool alloc=f->operator_token==TokenKind::KW_NEW;
        const auto& items=d.body.body->items;
        if(slot_.address&&ClassOf(sig->params[1])==slot_.address) {
            if(!slot_operator(d,f,b->next,alloc))return false;
        }else if(new_pointer(sig->params[1])) {
            if(alloc?(items.size!=1||!new_argument(inert_return(items[0]),b->next,true)):!items.empty())return false;
        }else {
            if(!new_dispatch(sig->params[1])||items.size!=1||!items[0])return false;
            const Expr* e=nullptr;
            if(alloc) {
                if(items[0]->kind!=StmtKind::Try)return false;
                const auto& tr=static_cast<const TryStmt&>(*items[0]);
                if(!search_block(tr.body,1)||tr.handlers.size!=1)return false;
                const auto& h=tr.handlers[0];
                const auto& x=h.exception;
                if(!x.ellipsis||x.declarator||!x.specifiers.empty()||x.declared||x.type||!search_block(h.body,1)||
                   !null_new_result(inert_return(h.body->items[0]),sig->element))return false;
                e=inert_return(tr.body->items[0]);
            }else {
                if(items[0]->kind!=StmtKind::Expression)return false;
                const auto* stmt=static_cast<const ExpressionStmt*>(items[0]);
                if(stmt->contract_assertion)return false;
                e=stmt->expression;
            }
            if(!new_forward(f,e,b))return false;
        }
        return inert_new_functions_.insert(f).second;
    }
    bool audit_dormant_new() {
        if(inert_new_functions_.empty()&&inert_new_providers_.empty())return true;
        const auto fail=[&](){unknown(UINT32_MAX,"allocation operator demand requires a separate storage and lifetime proof");return false;};
        // The implicit replaceable operators exist even without exceptions.
        // The overload set includes hidden predeclarations absent from the
        // lexical list. Deferred defaults can have uses without root nodes.
        for(const auto* f:new_overloads_) {
            if(!step(UINT32_MAX))return false;
            if(inert_new_providers_.contains(f))continue;
            if(f->odr_use_observations||f->demand_node||f->definition_demanded||
               (inert_new_functions_.contains(f)&&definitions_.contains(f)))return fail();
        }
        for(const auto* f:inert_new_providers_)
            if(!step(UINT32_MAX)||!new_overloads_.contains(f)||f->odr_use_observations!=1||!f->demand_node||f->definition_demanded||
               definitions_.contains(f))return fail();
        // Non-template, non-instantiated inline bodies record root demands
        // even when no caller reaches them. Reconcile only those exact calls.
        std::size_t matched=0;
        for(const auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function||inert_new_functions_.contains(n->function))return fail();
            if(!inert_new_providers_.contains(n->function))continue;
            if(!n->call||n->function->demand_node!=n)return fail();
            ++matched;
        }
        if(matched!=inert_new_providers_.size())return fail();
        out_.lookup_identity_checks+=inert_new_functions_.size()+matched;
        return true;
    }

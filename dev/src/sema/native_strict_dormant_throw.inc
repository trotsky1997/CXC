// SPDX-License-Identifier: Apache-2.0
// A defaulted exception constructor can have a root-epoch demand even
// when its sole use is in a dead inline helper. Bind it to the cast in
// the throw, check the raw caller before deduplication and require both
// functions to be absent after lowering. No runtime throw is licensed.
    struct DormantThrow {
        const FunctionEntity *helper=nullptr,*constructor=nullptr;
    } throw_;
    bool throw_helper(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        const auto* b=d.declared;
        const auto* a=d.attributes;
        if(throw_.helper||alloc_.next!=DormantAllocator::Done||!alloc_.length_error||
           !tag_mode(owner)||owner!=allocator_rt()||!step(d.location)||!f||!f->noreturn||!a||
           a->kind!=AttributeKind::NoReturn||!a->standard||a->gnu||a->on_type||a->on_class||
           a->next||a->pack||a->expression||!iterator_name(d.declarator,true)||d.specifiers.size!=2||
           !search_word(d.specifiers[0],TokenKind::KW_INLINE)||!search_word(d.specifiers[1],TokenKind::KW_VOID)||
           !b||b->kind!=BindingKind::Function||b->declared_in!=owner||b->hidden||b->invisible||
           b->introduced_by_using||b->entity!=f||!binding_identity(b)||!f->name||f->name!=b->name||
           d.declarator->name->last().identifier!=f->name||f->owner!=owner||!f->is_inline||
           f->internal_linkage||f->c_linkage||f->naked||f->is_static||f->member||f->is_operator||
           f->template_parameters||f->templated||f->primary||f->instantiated||f->is_consteval||
           f->is_constexpr||f->explicit_object||f->implicit||f->used||f->always_inline||f->gnu_inline||
           f->overloadable||f->unavailable||f->builtin!=BuiltinFunction::None||f->allocation!=AllocationRole::None||
           graph_.asm_label(f)||graph_.symbol_attributes(f)||graph_.throw_specification(f)||
           graph_.object_alias_index.find(f)!=PointerMap::kMissing||f->explicit_instantiation||
           f->extern_instantiation||f->explicit_specialization||!f->defined||f->defaulted||f->deleted||
           f->definition_demanded||f->demands||f->last_demand||f->contracts||f->constraint_predicate||
           f->exception_spec||f->nothrow||f->noexcept_pending||f->default_arguments||
           !checked_type(f->type)||f->type->kind!=TypeKind::Function||!IsVoid(f->type->element)||
           f->type->variadic||f->type->param_count||!f->parameters||f->parameters->ellipsis||
           !f->parameters->parameters.empty()||f->parameters!=d.declarator->suffixes[0].parameters||
           f->body!=&d.body||!f->scope||f->scope->entity!=f||f->scope->parent!=owner||
           f->scope->bindings||f->scope->directives||d.body.try_block||d.body.ctor_initializer||
           d.body.reserved_call||!d.body.body||d.body.body->items.size!=1)return false;
        const auto* names=graph_.names.find(owner,f->name);
        if(!names||names->type||names->value!=b||!names->functions||names->functions->binding!=b||
           names->functions->next)return false;
        const auto* s=d.body.body->items[0];
        if(!s||s->kind!=StmtKind::Throw)return false;
        const auto* e=static_cast<const ValueStmt*>(s)->value;
        const auto* x=e?e->facts:nullptr;
        if(!x||e->kind!=ExprKind::FunctionalCast||x->flags||!pair_conversion(e,LvalueTransform::None,true)||x->category!=ValueCategory::PRValue||
           !x->entity||x->entity->kind!=EntityKind::Function||!checked_type(x->type)||x->type->cv)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
        if(cast.compound_type||cast.compound_storage||cast.braced||cast.aggregate||!cast.arguments.empty()||
           cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name)return false;
        const auto* id=cast.type[0].name;
        const auto* cls=ClassOf(x->type);
        const auto* ctor=static_cast<const FunctionEntity*>(x->entity);
        const auto* base=alloc_.length_error->bases;
        const auto point=f->definition_ordinal;
        if(!cls||!base||base->base!=cls||base->next||base->is_virtual||base->access!=Access::Public||
           cls->owner!=alloc_.api||!interfaces_.default_target(cls,ctor)||!ctor->constructor||
           !ctor->defaulted||!ctor->nothrow||ctor->owner!=cls->scope||cls->default_constructor!=ctor||
           !plain_name(id)||id->last().identifier!=cls->name||!point||!isolated_at(alloc_.api,point)||
           !element_namespace(f->scope,id,alloc_.api,1,1,point))return false;
        throw_={f,ctor};
        return true;
    }
    bool throw_finish() {
        const auto* f=throw_.helper;
        if(!f)return true;
        const auto* ctor=throw_.constructor;
        const auto* uses=analyzer_.native_function_uses();
        const bool client=text_owner_.verified;
        if(!uses||!ctor||ctor->used||ctor->definition_demanded||
           (client?(f->used||f->definition_demanded||!f->demand_mark||!f->demand_node||
                    !f->demand_node->call||f->demand_node->function!=f||f->odr_use_observations!=5||
                    string_access_calls(f)!=1):(!alloc_quiet(f)||f->demand_mark))||
           ctor->odr_use_observations!=1||ctor->demands||ctor->last_demand||!ctor->demand_mark||
           !ctor->demand_node||!ctor->demand_node->call||ctor->demand_node->function!=ctor)return false;
        unsigned raw=0,roots=0,members=0,access=0;
        for(const auto& edge:*uses) {
            if(!step(UINT32_MAX)||edge.caller==ctor)return false;
            if(edge.target==f) {
                if(!client||!edge.call)return false;
                if(string_body(edge.caller))++members;
                else if(string_access_observed(edge))++access;
                else return false;
                continue;
            }
            if(edge.caller!=f&&edge.target!=ctor)continue;
            if(edge.caller!=f||edge.target!=ctor||!edge.call||++raw!=1)return false;
        }
        for(auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||n->function==f)return false;
            if(n->function==ctor&&(n!=ctor->demand_node||++roots!=1))return false;
        }
        if(raw!=1||roots!=1||members!=4u*client||access!=unsigned(client))return false;
        out_.dormant_throw_helper=f;
        out_.dormant_throw_constructor=ctor;
        out_.lookup_identity_checks+=2;
        return true;
    }

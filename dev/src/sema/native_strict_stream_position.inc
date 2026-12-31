// SPDX-License-Identifier: Apache-2.0
// Position patterns and independently bound layout-only specializations.
// No live stream, offset arithmetic or object use is authorized here.
    struct StreamPosition {
        const ClassEntity* primary=nullptr;
        const Binding* alias=nullptr;
        const VariableEntity* offset=nullptr;
        const VariableEntity* state=nullptr;
        std::array<const FunctionEntity*,10> methods{};
        unsigned measurements=0,positions=0,policies=0;
    } stream_;
    bool stream_class(const ClassEntity* c) const {
        return stream_.primary&&c&&(c==stream_.primary||c==units_.position||
            (c->templ&&c->templ->pattern==stream_.primary));
    }
    const VariableEntity* stream_field(const ClassEntity* c,const Decl* d,const DataMember* m,unsigned i) {
        const auto* v=m?initialized_private_field(c,d,m):nullptr;
        if(!v||m->ordinal!=i||v->type->cv||v->asm_gpr||graph_.asm_label(v)||graph_.symbol_attributes(v))
            return nullptr;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        const auto* a=v->member_initializer;
        if(decl.specifiers.size!=1||!a->arguments.empty()||a->array_copy||a->array_element||
           a->parenthesized_aggregate)return nullptr;
        if(i) {
            const auto* p=c->templ->head->parameters[0];
            if(!view_named(decl.specifiers[0],p->name)||!same_type(v->type,p->type)||
               a->kind!=InitializerKind::Braced||a->expression->kind!=ExprKind::BracedInit)return nullptr;
            const auto& list=static_cast<const BracedInitList&>(*a->expression);
            if(!list.elements.empty()||list.has_c_designators||list.designators||!list.c_designators.empty()||
               list.union_member||list.result_source)return nullptr;
        }else if(!wide_signed(v->type)||a->kind!=InitializerKind::Assign||!expected_literal(a->expression,"0"))
            return nullptr;
        return v;
    }
    bool stream_adjust(const Stmt* s,TokenKind op,const Identifier* dst,const Identifier* amount) {
        const auto* e=expected_binary(slot_expression(s),op,ExprKind::Assign);
        return e&&!e->facts&&opt_id(e->left,dst)&&opt_id(e->right,amount);
    }
    bool stream_copy(const CompoundItems& body,TokenKind op,const Identifier* arg) {
        const auto* d=slot_declaration(body[0]);
        if(!d||d->kind!=DeclKind::Simple)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(decl.attributes||decl.decomposition||decl.specifiers.size!=1||decl.declarators.size!=1||
           !search_word(decl.specifiers[0],TokenKind::KW_AUTO))return false;
        const auto& x=decl.declarators[0];
        const auto* a=x.initializer;
        if(!iterator_name(x.declarator,false)||!a||a->kind!=InitializerKind::Assign||
           !a->arguments.empty()||!view_keyword(slot_unary(a->expression,TokenKind::OP_STAR),TokenKind::KW_THIS))
            return false;
        const auto* id=x.declarator->name->last().identifier;
        return id!=arg&&stream_adjust(body[1],op,id,arg)&&opt_id(inert_return(body[2]),id);
    }
    bool stream_body(const FunctionEntity* f,unsigned i) {
        using K=TokenKind;
        const auto* offset=stream_.offset->name;
        const auto* state=stream_.state->name;
        const auto& body=f->body->body->items;
        const auto* arg=f->scope->bindings?f->scope->bindings->name:nullptr;
        if(f->type->param_count&&(!arg||arg==offset||arg==state))return false;
        if(i==1) {
            const auto* init=f->body->ctor_initializer;
            if(!init||init->initializers.size!=1||!body.empty())return false;
            const auto& x=init->initializers[0];
            return !x.braced&&!x.pack&&!x.list&&x.arguments.size==1&&
                expected_param_name(x.name,offset)&&opt_id(x.arguments[0],arg);
        }
        if(body.size!=(i<5||i==9?1u:i<7?2u:3u))return false;
        if(i<=3)return opt_id(inert_return(body[0]),i==2?offset:state);
        if(i==4)return stream_adjust(body[0],K::OP_ASS,state,arg);
        const auto op=i%2?K::OP_PLUSASS:K::OP_MINUSASS;
        if(i<=6)return stream_adjust(body[0],op,offset,arg)&&opt_return_this(body[1]);
        if(i<=8)return stream_copy(body,op,arg);
        const auto* diff=expected_binary(inert_return(body[0]),K::OP_MINUS);
        return diff&&!diff->facts&&opt_id(diff->left,offset)&&opt_receiver(diff->right,offset,arg);
    }
    bool stream_method(const ClassEntity* c,const Decl* d,unsigned i) {
        using K=TokenKind;
        const unsigned argc=i==0||i==2||i==3?0:1;
        const auto* f=up_method(d,c->scope,argc,0,false,i!=0,false,i==0,false,false,false,false);
        if(!f||f->constructor!=(i<2)||f->destructor||f->conversion!=(i==2)||f->is_operator!=(i>=5)||
           f->is_explicit||!f->inline_member||f->constraint_predicate||
           f->type->function_cv!=((i==2||i==3||i>=7)?kConst:0))return false;
        const auto* t=f->type;
        const auto* r=t->element;
        if(argc) {
            const auto* a=t->params[0];
            if(i==9) {
                if(!same_type(alloc_pointee(a,true,true),c->type))return false;
            }else if(!same_type(a,(i==4?stream_.state:stream_.offset)->type))return false;
        }
        if(i<2||i==4) {
            if(!IsVoid(r)||(i==4&&f->name!=stream_.methods[3]->name))return false;
        }else if(i==2||i==3||i==9) {
            if(!same_type(r,(i==3?stream_.state:stream_.offset)->type))return false;
        }else if(!same_type(i<7?alloc_pointee(r,true):r,c->type))return false;
        if(i>=5&&f->operator_token!=(i==5?K::OP_PLUSASS:i==6?K::OP_MINUSASS:i==7?K::OP_PLUS:K::OP_MINUS))
            return false;
        if(i&&!stream_body(f,i))return false;
        stream_.methods[i]=f;
        return true;
    }
    bool stream_template(const TemplateDecl& t,const Scope* owner) {
        const auto* w=alloc_spec(t);
        if(!units_.position||stream_.primary||!w||w->members.size!=13||!slot_public(w->members[2])||
           owner!=units_.policy->owner)return false;
        const auto* c=inert_record_primary(t,owner,w,1,false,TokenKind::KW_CLASS,false,nullptr,true,true);
        if(!c||c!=units_.position->templ->pattern||!forwards_.pending_position(c)||
           c->member_count!=2||!c->members||!c->members->next||c->members->next->next||
           !c->not_aggregate||!c->user_declared_constructor||!c->templ->definition_ordinal||
           !isolated_at(owner,c->templ->definition_ordinal))return false;
        stream_.offset=stream_field(c,w->members[0],c->members,0);
        stream_.state=stream_field(c,w->members[1],c->members->next,1);
        if(!stream_.offset||!stream_.state)return false;
        auto* b=c->scope->bindings;
        if(!b||b->entity!=stream_.offset||!b->next||b->next->entity!=stream_.state)return false;
        b=b->next->next;
        for(unsigned i=0;i<10;++i,b=b->next)
            if(!b||!stream_method(c,w->members[3+i],i)||function(b)!=stream_.methods[i])return false;
        if(b)return false;
        stream_.primary=c;
        out_.lookup_identity_checks+=13;
        return true;
    }
    bool stream_alias(const AliasDecl& d,const Scope* owner) {
        const auto* c=stream_.primary;
        const auto* b=d.declared;
        if(!c||stream_.alias||!mb_.alias||!mb_.record||owner!=c->owner||d.attributes||!d.name||
           !b||!b->entity||b->kind!=BindingKind::TypeAlias||b->name!=d.name||b->declared_in!=owner||
           b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner||b->entity->name!=b->name||
           b->hidden||b->invisible||b->aligned_alias||b->dependent||b->introduced_by_using||
           !binding_identity(b)||!same_type(b->type,units_.position->type)||!same_type(b->entity->type,b->type)||
           b->ordinal<=c->templ->definition_ordinal||!isolated_at(owner,b->ordinal))return false;
        const auto* n=invocation_name(d.type);
        const auto* slot=graph_.names.find(owner,d.name);
        if(!slot||slot->type!=b||slot->tag||slot->value||slot->functions||!n||n->global||n->typename_keyword||
           n->dependent_qualifier||n->components.size!=1||!invoke_component(n->last(),1)||
           !invoke_tag(c,owner,n->last()))return false;
        const auto& a=n->last().arguments[0];
        const auto* local=graph_.names.find(owner,mb_.alias->name);
        const auto* st=local?local->type:nullptr;
        if(a.expression||a.pack||!expected_param_name(invocation_name(a.type),mb_.alias->name)||
           !st||st->entity!=mb_.alias->entity||st->ordinal>=b->ordinal||st->invisible||st->hidden||
           !st->introduced_by_using||st->declared_in!=owner||!same_type(st->type,mb_.record->type)||
           !same_type(units_.position->templ->arguments[0],mb_.record->type))return false;
        stream_.alias=b;
        ++out_.sdk_inert_type_alias_checks;
        return true;
    }
    // A position can be completed while computing a layout. This is a
    // pending declaration, not a witness that any of its methods ran.
    bool position_declaration(const ClassEntity* c) {
        const auto* f=c?c->templ:nullptr;
        if(!f||!f->pattern||!c->type||c->type->kind!=TypeKind::Class||c->type->entity!=c||
           c->type->cv||c->type->target!=target_model::Target::Linux||f->explicit_specialization||f->dependent||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           f->role!=TemplateRole::Specialization||f->partial||f->partials||f->primary_arguments||
           f->definition||f->definition_parameters||f->head||f->enclosing||
           c->owner!=f->pattern->owner||c->name!=f->pattern->name||c->key!=f->pattern->key)return false;
        if(!c->complete)return !c->scope&&!c->members&&!c->member_count&&
            c->layout==FactState::NotStarted&&f->definition_state==FactState::NotStarted;
        return forwards_.pending_position(f->pattern)&&f->definition_state==FactState::Done&&
            c->scope&&c->scope->entity==c&&c->scope->kind==ScopeKind::Class&&!c->scope->directives&&
            c->scope->parent&&c->scope->parent->kind==ScopeKind::TemplateParameters&&
            c->scope->parent->parent==c->owner&&!c->scope->parent->directives&&
            c->member_count==2&&c->members&&c->members->next==c->last_member&&
            c->last_member&&!c->last_member->next&&c->members_initialized&&c->not_aggregate&&
            c->user_declared_constructor&&c->has_conversion_functions&&!c->member_initializer_active&&
            !c->base_count&&!c->bases&&!c->dependent_bases&&!c->inherits_constructors&&!c->declared_copy_kinds&&
            !c->is_final&&!c->anonymous&&!c->storage&&!c->dynamic&&!c->polymorphic&&!c->packed&&
            !c->alignment_request&&!c->pack&&!c->may_alias&&!c->contains_volatile_or_union;
    }
    bool position_field(const ClassEntity* c,const Binding* b,const DataMember* m,unsigned i) {
        const auto* p=i?stream_.state:stream_.offset;
        if(!b||b->kind!=BindingKind::Variable||b->declared_in!=c->scope||b->hidden||b->invisible||
           b->access!=Access::Private||b->introduced_by_using||!binding_identity(b)||
           b->entity->kind!=EntityKind::Variable||b->entity!=m->variable||b->name!=p->name||
           m->access!=Access::Private||m->ordinal!=i||m->offset!=64*i||m->overlapping||m->packed||m->bit_field)
            return false;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        const auto* a=v->member_initializer;
        const auto* loc=graph_.names.find(c->scope,p->name);
        if(!loc||loc->value!=b||loc->type||loc->functions||!v->member||v->owner!=c->scope||v->name!=p->name||
           v->data_member!=m||v->is_mutable||v->is_static||v->is_constexpr||v->is_thread_local||v->constructor||
           v->is_extern||v->is_constinit||v->bit_field||
           v->alignment_request||v->asm_gpr||graph_.asm_label(v)||graph_.symbol_attributes(v)||
           !same_type(v->type,b->type)||!same_type(v->type,i?mb_.record->type:p->type)||
           !v->initializer_pending||!a||!a->expression||a->expression->facts||!a->arguments.empty()||
           a->kind!=p->member_initializer->kind||a->array_element||a->array_copy||a->parenthesized_aggregate)
            return false;
        if(!i)return expected_literal(a->expression,"0");
        if(a->expression->kind!=ExprKind::BracedInit)return false;
        const auto& list=static_cast<const BracedInitList&>(*a->expression);
        return list.elements.empty()&&!list.has_c_designators&&!list.designators&&list.c_designators.empty()&&
            !list.union_member&&!list.result_source;
    }
    bool position_method(const ClassEntity* c,const Binding* b,unsigned i) {
        const auto* p=stream_.methods[i];
        const auto* f=function(b);
        if(!f||!p||!step(f->definition_location)||PatternOf(f)!=p||!f->instantiated||f->primary||
           f->templated||ArgumentsOf(f)||f->instantiation!=FactState::NotStarted||!alloc_quiet(f)||
           f->scope||f->owner!=c->scope||!f->has_implicit_object()||f->implicit||f->is_virtual||
           f->name!=p->name||f->name!=b->name||b->declared_in!=c->scope||b->access!=Access::Public||
           b->introduced_by_using||b->hidden||b->invisible||!binding_identity(b)||!same_type(b->type,f->type)||
           !f->defined||!f->is_inline||!f->inline_member||f->definition_location!=p->definition_location||
           f->parameters!=p->parameters||f->nothrow!=p->nothrow||f->noexcept_pending||f->defaulted!=p->defaulted||
           f->constructor!=p->constructor||f->destructor||f->conversion!=p->conversion||
           f->is_operator!=p->is_operator||(f->is_operator&&f->operator_token!=p->operator_token)||
           f->contracts||f->constraint_predicate||f->default_arguments||f->deleted||f->unavailable||
           f->is_explicit||f->is_static||f->is_consteval||f->is_constexpr||f->noreturn||
           !explicit_abi_supported(f)||graph_.symbol_attributes(f)||graph_.asm_label(f))return false;
        if(!i) {
            if(f->body||p->body)return false;
        }else if(!f->body||!p->body||f->body->body!=p->body->body||
                 f->body->ctor_initializer!=p->body->ctor_initializer||f->body->try_block||
                 f->body->reserved_call||f->definition_ordinal!=stream_.primary->templ->definition_ordinal)
            return false;
        const auto* t=f->type;
        if(t->kind!=TypeKind::Function||t->variadic||t->function_cv!=p->type->function_cv||
           t->param_count!=p->type->param_count||!checked_type(t->element))return false;
        if(t->param_count) {
            if(!t->params||!checked_type(t->params[0]))return false;
            const auto* x=t->params[0];
            if(i==9) {
                if(!same_type(alloc_pointee(x,true,true),c->type))return false;
            }else if(!same_type(x,i==4?mb_.record->type:stream_.offset->type))return false;
        }
        const auto* result=t->element;
        if(i==3)return same_type(result,mb_.record->type);
        if(i>=5&&i<=8)return same_type(i<7?alloc_pointee(result,true):result,c->type);
        return same_type(result,p->type->element);
    }
    bool position_layout(const ClassEntity* c) {
        if(!stream_.measurements||!mb_.alias||!mb_.record||c->templ->pattern!=stream_.primary||
           c->layout!=FactState::Done||c->size!=16||c->alignment!=8||c->nvsize!=16||
           !same_type(c->templ->arguments[0],mb_.record->type)||!c->destructor||
           !c->destructor->implicit||!c->destructor->trivial||!alloc_quiet(c->destructor)||
           c->default_constructor||c->copy_constructor||c->move_constructor||c->copy_assignment||c->move_assignment||
           c->copy_members!=FactState::NotStarted||c->implicit_default_constructor)return false;
        uint64_t size=0,align=0;
        if(!analyzer_.object_layout(c->type,size,align)||size!=16||align!=8||
           !analyzer_.object_layout(stream_.offset->type,size,align)||size!=8||align!=8||
           !analyzer_.object_layout(mb_.record->type,size,align)||size!=8||align!=2)return false;
        auto* b=c->scope->bindings;
        if(!position_field(c,b,c->members,0)||!position_field(c,b->next,c->last_member,1))return false;
        b=b->next->next;
        for(unsigned i=0;i<10;++i,b=b->next)
            if(!b||!position_method(c,b,i))return false;
        if(b)return false;
        out_.lookup_identity_checks+=12;
        return true;
    }
    // Account separately for the two possible new cache requests. Reading
    // the direct namespace alias makes no request. The nested alias names
    // the character policy, and a written specialization names the position.
    struct PositionRequests {
        unsigned positions=0,policies=0,measurements=0;
    };
    bool position_operand(const Name* n,PositionRequests& pending) {
        const auto* p=stream_.primary;
        if(!n||!p||!stream_.alias||!units_.position||
           n->dependent_qualifier||n->typename_keyword||n->components.size<2||n->components.size>3||
           invoke_namespace(graph_.global,n->components[0])!=p->owner||!isolated_at(p->owner,0))return false;
        const auto& name=n->components[1];
        if(n->components.size==3) {
            if(unit_argument(name)!=0||!invoke_tag(units_.policy,p->owner,name)||!invoke_component(n->last(),0))
                return false;
            const auto* field=units_.narrow->scope->bindings->next->next;
            if(n->last().identifier!=field->name||!same_type(field->type,units_.position->type))return false;
            ++pending.policies;
        }else if(invoke_component(name,0)) {
            if(name.identifier!=stream_.alias->name||!same_type(stream_.alias->type,units_.position->type))return false;
        }else {
            if(!invoke_component(name,1)||!invoke_tag(p,p->owner,name)||!mb_.alias)return false;
            const auto& a=name.arguments[0];
            const auto* st=invocation_name(a.type);
            if(a.pack||a.expression||!st||st->typename_keyword||!plain_name(st)||
               st->last().identifier!=mb_.alias->name)return false;
            // multibyte_record checked the namespace-scope typedef,
            // stream_alias checked the import of that same binding.
            if(st->components.size!=1&&(st->components.size!=2||
               invoke_namespace(graph_.global,st->components[0])!=p->owner))return false;
            ++pending.positions;
        }
        return true;
    }
    bool position_identity(const StaticAssertDecl& d,PositionRequests& pending) {
        const auto& t=static_cast<const BuiltinTraitExpr&>(*d.condition);
        const auto* fact=graph_.class_identity_assertion_observations.find(&t);
        const auto* p=units_.position;
        if(!p||t.trait!=GnuTrait::IsSame||t.types.size!=2||t.operand||!t.facts||t.facts->entity||
           !pair_bool(t.facts->type)||t.facts->category!=ValueCategory::PRValue||
           t.facts->flags!=kFolded||t.facts->value!=1||!fact||fact->assertion!=&d||
           fact->scope!=graph_.global||fact->bits!=1||!same_type(fact->result,t.facts->type)||
           !same_type(fact->first,p->type)||!same_type(fact->second,p->type))return false;
        return position_operand(invocation_name(t.types[0]),pending)&&
               position_operand(invocation_name(t.types[1]),pending)&&
               pending.positions<=1&&pending.policies<=1&&(pending.positions||pending.policies);
    }
    bool position_test(const Expr* test,PositionRequests& pending) {
        using K=TokenKind;
        const auto* cmp=expected_binary(test,K::OP_EQ);
        if(!cmp||cmp!=test||cmp->alternative||!cmp->facts||cmp->facts->flags||cmp->facts->entity||
           !pair_bool(cmp->facts->type)||cmp->facts->category!=ValueCategory::PRValue)return false;
        const auto* x=cmp->left;
        if(!x||!x->facts||x->facts->flags!=kSpecializationQuery||x->facts->entity||!sc_word(x->facts->type)||
           !pair_conversion(x,LvalueTransform::None,false))return false;
        const TypeId* type=nullptr;
        const bool size=x->kind==ExprKind::Sizeof;
        if(size) {
            const auto& v=static_cast<const SizeofExpr&>(*x);
            if(v.operand)return false;
            type=v.type;
        }else {
            if(x->kind!=ExprKind::TypeTrait)return false;
            const auto& v=static_cast<const TypeTraitExpr&>(*x);
            if(v.keyword!=K::KW_ALIGNOF||v.operand)return false;
            type=v.type;
        }
        const unsigned bytes=size?16u:8u;
        const auto* q=graph_.expected_alternative_observations.layout(x);
        if(!q||!units_.position||q->owner!=units_.position||!same_type(q->operand,units_.position->type)||
           !same_type(q->result,x->facts->type)||q->bits!=bytes||
           x->facts->value!=bytes||!sc_number(cmp->right,bytes)||!int32(cmp->right->facts->type)||
           !position_operand(invocation_name(type),pending))return false;
        ++pending.measurements;
        return true;
    }
    bool position_assertion(const StaticAssertDecl& d,const Scope* scope) {
        if(!stream_.alias||scope!=graph_.global||d.user_defined_message||d.has_message||!d.condition||
           (d.condition->kind!=ExprKind::BuiltinTrait&&d.condition->kind!=ExprKind::Binary)||
           !step(d.location))return false;
        PositionRequests pending;
        if(d.condition->kind==ExprKind::BuiltinTrait) {
            if(!position_identity(d,pending))return false;
        }else if(const auto* both=expected_binary(d.condition,TokenKind::OP_LAND)) {
            if(both!=d.condition||both->alternative||!both->facts||both->facts->entity||both->facts->flags||
               !pair_bool(both->facts->type)||!position_test(both->left,pending)||
               !position_test(both->right,pending))return false;
        }else if(!position_test(d.condition,pending))return false;
        // A failed alternative in the shared static_assert dispatcher
        // must not pay for a specialization request at a different site.
        stream_.positions+=pending.positions;
        stream_.policies+=pending.policies;
        stream_.measurements+=pending.measurements;
        out_.lookup_identity_checks+=pending.measurements?pending.measurements:2;
        out_.constant_value_checks+=pending.measurements?pending.measurements:1;
        return true;
    }
    unsigned position_extra(const ClassEntity* c) const {
        return c==units_.position?stream_.positions:c==units_.narrow?stream_.policies:0u;
    }
    bool stream_finish() {
        if(!stream_.primary)return !units_.position||!units_.position->complete;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||!stream_.alias||!units_.position_seen)return false;
        const auto* c=units_.position;
        if(!c||(c->complete?!position_layout(c):bool(stream_.measurements)))return false;
        auto owned=[&](const FunctionEntity* f) {
            return f&&(f->owner==stream_.primary->scope||(c->scope&&f->owner==c->scope));
        };
        for(const auto* f:stream_.methods)if(!quiet_method(f)||!owned(f))return false;
        for(const auto& use:*uses)if(!step(UINT32_MAX)||owned(use.caller)||owned(use.target))return false;
        for(auto* v:analyzer_.demanded_variables())
            if(!v||!step(UINT32_MAX)||v->owner==stream_.primary->scope||(c->scope&&v->owner==c->scope)||
               stream_class(ClassOf(v->type)))return false;
        return true;
    }

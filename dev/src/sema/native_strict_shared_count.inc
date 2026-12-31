// SPDX-License-Identifier: Apache-2.0
// Closed, non-emitted strong counter and observer/control declarations.
// This is a description of the typed sites, not proof of a live atomic
// operation, its pointee lifetime, a callback target or a reference count.
    struct DormantCount {
        enum Role : unsigned { Initialize, Copy, Assign, Read, Retain, Drop,
                               Control, Observe, Unobserve, Release, CountDtor, ControlDtor, Count };
        const FunctionEntity* fn[Count]{};
        const ClassEntity *word=nullptr,*control=nullptr;
        const VariableEntity *bound=nullptr,*cell=nullptr,*strong=nullptr,*observers=nullptr;
        const VariableEntity *dispose=nullptr,*reclaim=nullptr;
        const FunctionEntity* trap=nullptr;
        bool layout=false;
        unsigned atomics=0,callbacks=0;
    } sc_;
    using SC=DormantCount;
    static bool sc_word(const Type* t,unsigned cv=0) {
        return wide_unsigned(t)&&t->cv==cv;
    }
    static bool sc_number(const Expr* e,uint64_t number) {
        const auto* x=e?e->facts:nullptr;
        if(!x||x->entity||x->value!=number||x->flags!=(number?0u:unsigned(kNullLiteral))||
           x->category!=ValueCategory::PRValue||e->kind!=ExprKind::Literal)return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        return !l.floating&&!l.imaginary&&!l.bit_int&&!l.has_string_value;
    }
    bool sc_check_layout(const StaticAssertDecl& d,const ClassEntity* cls) {
        const auto* test=expected_binary(d.condition,TokenKind::OP_LAND);
        if(!test||d.user_defined_message||d.has_message||!test->facts||test->facts->flags||
           test->facts->entity||!pair_bool(test->facts->type))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* cmp=expected_binary(i?test->right:test->left,TokenKind::OP_EQ);
            if(!cmp||!cmp->facts||cmp->facts->flags||cmp->facts->entity||!pair_bool(cmp->facts->type)||
               !sc_number(cmp->right,8)||!int32(cmp->right->facts->type))return false;
            const auto* l=cmp->left;
            if(!l||!l->facts||l->facts->flags||l->facts->entity||!sc_word(l->facts->type)||l->facts->value!=8||
               !pair_conversion(l,LvalueTransform::None,false))return false;
            const TypeId* t=nullptr;
            if(i) {
                if(l->kind!=ExprKind::TypeTrait)return false;
                const auto& v=static_cast<const TypeTraitExpr&>(*l);
                if(v.keyword!=TokenKind::KW_ALIGNOF||v.operand)return false;
                t=v.type;
            }else {
                if(l->kind!=ExprKind::Sizeof)return false;
                const auto& v=static_cast<const SizeofExpr&>(*l);
                if(v.operand)return false;
                t=v.type;
            }
            if(!t||!selector_empty_declarator(t->declarator))return false;
            if(cls) {
                if(!expected_param_name(invocation_name(t),cls->name))return false;
            }else if(t->specifiers.size!=2||!search_word(t->specifiers[0],TokenKind::KW_UNSIGNED)||
                     !search_word(t->specifiers[1],TokenKind::KW_LONG))return false;
        }
        return true;
    }
    bool sc_assertion(const StaticAssertDecl& d,const Scope* ns) {
        if(!sc_.word||sc_.layout||sc_.control||sc_.word->owner!=ns||!sc_check_layout(d,sc_.word))return false;
        const auto* e=graph_.names.find(ns,sc_.word->name);
        if(!e||e->value||!e->type||e->tag!=e->type||e->tag->entity!=sc_.word)return false;
        sc_.layout=true;
        return true;
    }
    bool sc_limit(const Decl* item,const ClassEntity* c) {
        if(!item||item->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*item);
        if(d.attributes||d.decomposition||d.declarators.size!=1||d.specifiers.size!=4)return false;
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* entity=b?b->entity:nullptr;
        const auto* v=entity&&entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(entity):nullptr;
        const auto* found=v&&v->name?graph_.names.find(c->scope,v->name):nullptr;
        if(!v||!found||found->value!=b||!binding_identity(b)||b->name!=v->name||b->declared_in!=c->scope||
           b->kind!=BindingKind::Variable||b->introduced_by_using||b->access!=Access::Public||
           !search_scalar_declarator(x.declarator)||x.declarator->name->last().identifier!=v->name||
           v->owner!=c->scope||!v->is_static||!v->is_constexpr||!v->is_inline||!v->inline_member_definition||
           v->member||v->alignment_request||v->is_thread_local||v->constructor||v->templ||
           !sc_word(v->type,kConst)||!same_type(v->type,b->type)||v->constant!=ConstantState::Value||
           v->value.bits!=uint64_t(INT64_MAX)||!x.initializer||x.initializer!=v->member_initializer||
           x.initializer->kind!=InitializerKind::Assign||graph_.asm_label(v)||graph_.symbol_attributes(v)||
           graph_.object_alias_index.find(v)!=PointerMap::kMissing)return false;
        const auto* val=x.initializer->expression;
        if(!val||val->kind!=ExprKind::Cast||!val->facts||val->facts->entity||val->facts->flags||
           !sc_word(val->facts->type))return false;
        const auto& cast=static_cast<const CastExpr&>(*val);
        if(cast.cast!=TokenKind::KW_STATIC_CAST||!sc_number(cast.operand,INT64_MAX)||
           !wide_signed(cast.operand->facts->type))return false;
        sc_.bound=v;
        return true;
    }
    const ClassEntity* sc_record(const ClassSpecifier& w,const Scope* ns,bool control) {
        if(w.final||w.pack||w.storage||w.has_base_clause||!w.bases.empty()||!plain_name(w.name)||w.name->qualified()||
           w.members.size!=(control?9u:10u)||w.key!=(control?TokenKind::KW_STRUCT:TokenKind::KW_CLASS))return nullptr;
        const auto* attr=w.attributes;
        if(control?bool(attr):(!attr||attr->kind!=AttributeKind::Alignas||attr->gnu||attr->pack||attr->next||
               attr->type||!sc_number(attr->expression,8)))return nullptr;
        const auto* e=graph_.names.find(ns,w.name->last().identifier);
        const auto* b=e&&e->tag==e->type&&!e->value?e->tag:nullptr;
        if(!b||b->kind!=BindingKind::Type||!b->entity||b->entity->kind!=EntityKind::Class||
           b->hidden||b->invisible||b->introduced_by_using||b->declared_in!=ns||!binding_identity(b))return nullptr;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        const auto* dtor=c->destructor;
        if(c->owner!=ns||c->name!=b->name||c->key!=w.key||c->templ||!c->complete||c->empty||c->anonymous||
           !c->scope||c->scope->entity!=c||c->scope->parent!=ns||c->scope->kind!=ScopeKind::Class||
           c->scope->directives||c->pack||c->packed||c->may_alias||c->bases||c->base_count||(c->alignment_request&&c->alignment_request_gnu)||
           c->alignment_request!=(control?0u:8u)||c->inherits_constructors||c->has_conversion_functions||
           c->dynamic||c->polymorphic||c->contains_volatile_or_union||!c->members||!c->last_member||
           c->member_count!=(control?4u:1u)||c->members_initialized||!c->user_declared_constructor||
           !checked_type(c->type)||c->type->target!=target_model::Target::Linux||
           !alloc_quiet(dtor)||!dtor->implicit||!dtor->trivial||dtor->deleted||dtor->owner!=c->scope||
           c->copy_constructor||c->copy_assignment||c->move_constructor||c->move_assignment)return nullptr;
        if(control) {
            // Never ask for layout of the control block. A concrete
            // consumer must provide its own independent lifetime proof.
            if(c->layout!=FactState::NotStarted||c->size||c->alignment||c->default_constructor)return nullptr;
        }else if(c->layout!=FactState::Done||c->size!=8||c->alignment!=8||c->members->offset||
                 c->members->ordinal||c->members->next||c->members!=c->last_member)return nullptr;
        sc_.fn[control?SC::ControlDtor:SC::CountDtor]=dtor;
        return c;
    }
    bool sc_method(const Decl* d,SC::Role role) {
        const bool ctor=role==SC::Initialize||role==SC::Control;
        const bool deleted=role==SC::Copy||role==SC::Assign;
        const unsigned arity=role==SC::Control?2:role<=SC::Assign?1:0;
        const auto* c=role<SC::Control?sc_.word:sc_.control;
        const auto* scope=c->scope;
        if(!d||!step(d->location))return false;
        const Binding* b=nullptr;
        const Declarator* dec=nullptr;
        const FunctionBody* body=nullptr;
        const Initializer* init=nullptr;
        if(ctor||role==SC::Copy) {
            if(d->kind!=DeclKind::SpecialMember)return false;
            const auto& x=static_cast<const SpecialMemberDecl&>(*d);
            if(x.attributes||x.definition!=ctor)return false;
            b=x.declared;dec=x.declarator;init=x.initializer;body=&x.body;
        }else if(role==SC::Assign) {
            if(d->kind!=DeclKind::Simple)return false;
            const auto& x=static_cast<const SimpleDecl&>(*d);
            if(x.attributes||x.decomposition||x.declarators.size!=1)return false;
            const auto& y=x.declarators[0];
            b=y.declared;dec=y.declarator;init=y.initializer;
        }else {
            if(d->kind!=DeclKind::Function)return false;
            const auto& x=static_cast<const FunctionDecl&>(*d);
            if(x.attributes)return false;
            b=x.declared;dec=x.declarator;body=&x.body;
        }
        const auto* f=function(b);
        if(!f||!b||!binding_identity(b)||b->entity!=f||b->declared_in!=scope||b->introduced_by_using||
           b->kind!=BindingKind::Function||b->invisible||b->hidden||b->access!=Access::Public||!f->name||
           b->name!=f->name||f->owner!=scope||!f->member||!f->defined||f->templated||f->is_static||
           f->is_virtual||f->implicit||f->explicit_object||f->constructor!=(ctor||role==SC::Copy)||
           f->is_operator!=(role==SC::Assign)||(role==SC::Assign&&f->operator_token!=TokenKind::OP_ASS)||
           f->is_constexpr!=(role==SC::Initialize)||f->is_explicit!=(role==SC::Initialize)||
           f->is_inline==deleted||f->inline_member==deleted||f->is_consteval||f->nothrow==deleted||
           f->exception_spec==deleted||f->noexcept_pending||f->defaulted||f->deleted!=deleted||
           f->c_linkage||f->internal_linkage||f->overloadable||f->unavailable||f->always_inline||f->gnu_inline||
           f->builtin!=BuiltinFunction::None||f->allocation!=AllocationRole::None||f->deletion_diagnostic||
           f->befriending||f->instantiated||f->primary||PatternOf(f)||ArgumentsOf(f)||f->contracts||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->constraint_predicate||
           f->used||f->definition_demanded||f->denotes||!explicit_abi_supported(f)||
           graph_.symbol_attributes(f)||graph_.throw_specification(f)||
           !dec||dec->nested||dec->attributes||dec->abstract||dec->pack!=PackPosition::None||
           dec->suffixes.size!=1||dec->suffixes[0].parameters!=f->parameters||RequiresClause(&dec->suffixes[0])||
           !checked_type(f->type)||f->type->kind!=TypeKind::Function||!checked_type(f->type->element)||
           f->type->function_cv!=(role==SC::Read?kConst:0)||f->type->ref!=RefQualifier::None||f->type->variadic||
           f->type->param_count!=arity||(arity&&!f->type->params)||!f->parameters||f->parameters->ellipsis||
           f->parameters->parameters.size!=arity||f->parameters->has_defaults!=(role==SC::Initialize)||
           bool(f->default_arguments)!=(role==SC::Initialize)||f->type->element->cv)return false;
        const auto* t=f->type;
        if(deleted) {
            if(!init||init->kind!=InitializerKind::Delete||init->expression||!init->arguments.empty()||
               f->body||f->scope||f->inits||f->init_count||f->definition_location||
               !same_type(alloc_pointee(t->params[0],true,true),c->type)||
               (role==SC::Copy?!IsVoid(t->element):!same_type(alloc_pointee(t->element,true),c->type)))return false;
        }else {
            if(init||!f->scope||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||f->unanalyzed_body||
               f->scope->parent!=scope||!body||f->body!=body||!body->body||body->try_block||body->reserved_call||
               f->definition_location!=d->location+1||bool(body->ctor_initializer)!=ctor||
               f->init_count!=(ctor?c->member_count:0)||bool(f->inits)!=ctor||!exc_parameters(f,EH::Hold))return false;
            if(role==SC::Initialize) {
                const auto* a=f->parameters->parameters[0];
                const auto* def=a?a->default_argument:nullptr;
                if(!sc_word(t->params[0])||c->default_constructor!=f||!def||def->kind!=InitializerKind::Assign||
                   def->expression!=f->default_arguments[0]||!sc_number(def->expression,1)||
                   !int32(def->expression->facts->type))return false;
            }
            if(role==SC::Control&&(!same_type(t->params[0],sc_.dispose->type)||
                                   !same_type(t->params[1],sc_.reclaim->type)))return false;
            if(role==SC::Read||role==SC::Drop) {
                if(!sc_word(t->element))return false;
            }else if(role==SC::Retain?!pair_bool(t->element):!IsVoid(t->element))return false;
        }
        sc_.fn[role]=f;
        return true;
    }
    bool sc_declaration(const ClassDecl& d,const Scope* ns) {
        if(!tag_mode(ns)||sc_.control||grouped_observation_||d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        const bool control=sc_.word!=nullptr;
        if(!w||(control&&(!sc_.layout||ns!=sc_.word->owner)))return false;
        const auto* c=sc_record(*w,ns,control);
        if(!c)return false;
        const auto& m=w->members;
        if(control) {
            const auto* a=alloc_member_alias(c,m[0]);
            const auto* sig=a?alloc_pointee(a->declared->type):nullptr;
            if(!sig||sig->kind!=TypeKind::Function||!checked_type(sig)||sig->param_count!=1||!sig->params||
               sig->function_cv||sig->variadic||sig->ref!=RefQualifier::None||!sig->element||!IsVoid(sig->element)||
               !sig->owner||sig->owner->kind!=TypeKind::Value||sig->owner->bound!=1||!pair_bool(sig->owner->element)||
               !same_type(alloc_pointee(sig->params[0]),c->type))return false;
            const auto* field=c->members;
            const VariableEntity** fields[]={&sc_.strong,&sc_.observers,&sc_.dispose,&sc_.reclaim};
            for(unsigned i=0;i<4;++i) {
                const auto* v=slot_field(c,m[1+i],field,Access::Public);
                if(!v||field->ordinal!=i||!same_type(v->type,i<2?sc_.word->type:a->declared->type))return false;
                *fields[i]=v;
                field=field->next;
            }
            if(field)return false;
            sc_.control=c;
            for(unsigned i=SC::Control;i<=SC::Release;++i)if(!sc_method(m[i-1],static_cast<SC::Role>(i)))return false;
        }else {
            const auto* v=slot_field(c,m[1],c->members,Access::Private);
            if(!v||!sc_word(v->type)||!slot_public(m[2])||!m[0]||m[0]->kind!=DeclKind::StaticAssert||
               !sc_check_layout(static_cast<const StaticAssertDecl&>(*m[0]),nullptr)||!sc_limit(m[3],c))return false;
            sc_.word=c;sc_.cell=v;
            for(unsigned i=0;i<=SC::Drop;++i)if(!sc_method(m[4+i],static_cast<SC::Role>(i)))return false;
        }
        return true;
    }
    static bool sc_plain(const Expr* e) {
        const auto* x=e?e->facts:nullptr;
        return x&&x->category==ValueCategory::PRValue&&!x->entity&&!x->flags;
    }
    bool sc_value(const Expr* e,const Entity* entity,unsigned flags=0,bool constant=false) {
        const auto* x=e?e->facts:nullptr;
        return entity&&x&&x->entity==entity&&x->flags==flags&&x->category==ValueCategory::LValue&&
            x->type&&entity->type&&same_type(x->type->unqualified,entity->type->unqualified)&&x->type->cv==(constant?kConst:0)&&
            expected_param_name(expected_id(e),entity->name);
    }
    bool sc_read(const Expr* e,const Entity* v,bool init=false,bool truth=false,bool returning=false) {
        const auto* x=e?e->facts:nullptr;
        const auto* c=x?x->conversion:nullptr;
        if(!v||!x||x->entity!=v||!same_type(v->type,x->type)||!sc_word(x->type,x->type->cv)||
           x->category!=(returning?ValueCategory::XValue:ValueCategory::LValue)||
           x->flags!=(v==sc_.bound?unsigned(kStaticConstant):0u)||
           (v==sc_.bound&&x->value!=uint64_t(INT64_MAX))||!expected_param_name(expected_id(e),v->name)||
           !pair_standard(c)||c->constructor||c->argument||c->initialization!=init||
           c->first!=LvalueTransform::LvalueToRvalue)return false;
        return truth?c->second==ValueConversion::Boolean&&pair_bool(c->target):
                     c->second==ValueConversion::None&&sc_word(c->target);
    }
    bool sc_guard(const Expr* e,TokenKind op,const Entity* variable) {
        const auto* k=expected_binary(e,op);
        return k&&k==e&&sc_plain(k)&&pair_bool(k->facts->type)&&sc_read(k->left,variable)&&sc_read(k->right,sc_.bound);
    }
    bool sc_trap(const Stmt* stmt) {
        const auto* e=slot_expression(stmt);
        const auto* x=e?e->facts:nullptr;
        if(!x||e->kind!=ExprKind::Call||x->flags!=kDirectCall||!x->entity||x->entity->kind!=EntityKind::Function||
           x->category!=ValueCategory::PRValue||x->conversion||!IsVoid(x->type))return false;
        const auto* target=static_cast<const FunctionEntity*>(x->entity);
        const auto& call=static_cast<const CallExpr&>(*e);
        if(!call.arguments.empty()||!call.callee||!call.callee->facts||call.callee->facts->entity!=target||
           call.callee->facts->flags||call.callee->facts->conversion||target->builtin!=BuiltinFunction::Trap||
           !expected_param_name(expected_id(call.callee),target->name)||(sc_.trap&&sc_.trap!=target))return false;
        sc_.trap=target;
        return true;
    }
    bool sc_init(const FunctionEntity* f,const ClassEntity* cls) {
        const bool control=cls==sc_.control;
        const auto& init=f->body->ctor_initializer->initializers;
        const auto& body=f->body->body->items;
        if(init.size!=(control?2u:1u)||body.size!=unsigned(!control))return false;
        auto* field=cls->members;
        auto* arg=f->scope->bindings;
        for(unsigned i=0;i<f->init_count;++i,field=field->next) {
            const auto& plan=f->inits[i];
            const bool implicit=control&&i<2;
            if(!field||plan.base||plan.member!=field||plan.inner||plan.inner_count||plan.parameter_copy||
               plan.forwards||plan.default_initializer||plan.designated==implicit)return false;
            if(implicit) {
                if(plan.constructor!=sc_.fn[SC::Initialize]||plan.mem_initializer)return false;
                continue;
            }
            const auto& m=init[control?i-2:i];
            if(!arg||plan.mem_initializer!=&m||plan.constructor||m.list||m.braced||m.pack||m.arguments.size!=1||
               !expected_param_name(m.name,field->variable->name)||!exc_parameter(m.arguments[0],arg)||
               !pair_conversion(m.arguments[0],LvalueTransform::LvalueToRvalue,true))return false;
            arg=arg->next;
        }
        if(field||arg)return false;
        if(control)return true;
        const auto* branch=search_if(body[0]);
        return branch&&sc_guard(branch->condition.expression,TokenKind::OP_GT,f->scope->bindings->entity)&&
            sc_trap(branch->then_branch);
    }
    static bool sc_bit(const Expr* e,bool yes) {
        return sc_plain(e)&&pair_bool(e->facts->type)&&e->facts->value==uint64_t(yes)&&
            e->kind==ExprKind::KeywordLiteral&&
            static_cast<const KeywordLiteralExpr*>(e)->keyword==(yes?TokenKind::KW_TRUE:TokenKind::KW_FALSE);
    }
    bool sc_order(const Expr* e,unsigned value) {
        return sc_number(e,value)&&int32(e->facts->type)&&pair_conversion(e,LvalueTransform::None,true);
    }
    bool sc_addr(const Expr* e,const Entity* v,bool cv) {
        const auto* a=slot_unary(e,TokenKind::OP_AMP);
        return sc_plain(e)&&sc_value(a,v,v==sc_.cell?unsigned(kImplicitThis):0u,cv)&&
            !a->facts->conversion&&sc_word(alloc_pointee(e->facts->type,false,cv))&&
            pair_conversion(e,LvalueTransform::None,false);
    }
    // Match the full intrinsic metadata, including absence of generic
    // runtime/buffer flags or implicit ordering. Validate address, the
    // observed local overwritten on CAS failure and every order operand.
    bool sc_atomic(const Expr* e,Intrinsic op,const VariableEntity* observed=nullptr,bool local=false) {
        const auto* x=e?e->facts:nullptr;
        const bool load=op==Intrinsic::AtomicLoadN;
        const bool cas=op==Intrinsic::AtomicCompareExchangeN;
        if(!x||e->kind!=ExprKind::Call||x->entity||x->category!=ValueCategory::PRValue||
           x->flags!=(local?unsigned(kImplicit|kIntrinsic):unsigned(kIntrinsic))||
           x->value!=uint64_t(op)||(cas?!pair_bool(x->type):!sc_word(x->type))||
           !pair_standard(x->conversion)||x->conversion->constructor||x->conversion->argument||
           x->conversion->first!=LvalueTransform::None||x->conversion->second!=ValueConversion::None||
           x->conversion->initialization==cas)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto& a=call.arguments;
        const auto* callee=call.callee;
        const auto* name=expected_id(callee);
        if(!plain_name(name)||name->qualified()||callee->facts||a.size!=(load?2u:cas?6u:3u)||
           !sc_addr(a[0],sc_.cell,load&&!local))return false;
        const auto* id=name->last().identifier;
        GnuBuiltinEntry info{};
        if(!id||!FindGnuBuiltin(id->spelling,id->length,info)||info.builtin!=GnuBuiltin::Atomic||
           unsigned(info.variant)+unsigned(Intrinsic::AtomicLoadN)!=unsigned(op))return false;
        if(load) {
            if(!sc_order(a[1],0))return false;
        }else if(cas) {
            const auto* add=expected_binary(a[2],TokenKind::OP_PLUS);
            if(!observed||!sc_addr(a[1],observed,false)||!add||add!=a[2]||!sc_plain(add)||
               !sc_word(add->facts->type)||!sc_read(add->left,observed)||!sc_number(add->right,1)||
               !int32(add->right->facts->type)||!sc_bit(a[3],false)||
               !sc_order(a[4],2)||!sc_order(a[5],0))return false;
        }else if(op!=Intrinsic::AtomicFetchSub||!sc_number(a[1],1)||!sc_word(a[1]->facts->type)||
                 !sc_order(a[2],4))return false;
        ++sc_.atomics;
        return true;
    }
    const VariableEntity* sc_local(const FunctionEntity* f,const Stmt* s,bool release) {
        const auto* d=slot_declaration(s);
        if(!d||d->kind!=DeclKind::Simple)return nullptr;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(decl.decomposition||decl.attributes||decl.declarators.size!=1||
           decl.specifiers.size!=(release?2u:1u)||(release&&!search_word(decl.specifiers[0],TokenKind::KW_CONST))||
           !search_word(decl.specifiers[release],TokenKind::KW_AUTO))return nullptr;
        const auto& item=decl.declarators[0];
        const auto* b=item.declared;
        const auto* block=b?b->declared_in:nullptr;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->bindings!=b||b->next||block->directives||
           b->kind!=BindingKind::Variable||!b->entity||b->entity->owner!=block||b->entity->kind!=EntityKind::Variable||
           !b->name||b->name!=b->entity->name||!same_type(b->type,b->entity->type)||
           !sc_word(b->type,release?kConst:0)||!search_scalar_declarator(item.declarator)||
           item.declarator->name->last().identifier!=b->name||!item.initializer||
           item.initializer->kind!=InitializerKind::Assign)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(v->is_static||v->is_extern||v->is_thread_local||v->member||v->constructor||v->alignment_request||
           v->asm_gpr||v->is_constexpr||v->c_scope_cleanup||v->structured_binding||
           !sc_atomic(item.initializer->expression,release?Intrinsic::AtomicFetchSub:Intrinsic::AtomicLoadN,nullptr,true))
            return nullptr;
        return v;
    }
    bool sc_atomic_bodies() {
        const auto& read=sc_.fn[SC::Read]->body->body->items;
        if(read.size!=1||!sc_atomic(inert_return(read[0]),Intrinsic::AtomicLoadN))return false;
        const auto* retain=sc_.fn[SC::Retain];
        const auto& plus=retain->body->body->items;
        if(plus.size!=3||!plus[1]||plus[1]->kind!=StmtKind::While||!sc_bit(inert_return(plus[2]),false))return false;
        const auto* v=sc_local(retain,plus[0],false);
        const auto& loop=static_cast<const ConditionalLoopStmt&>(*plus[1]);
        const auto* guard=expected_binary(loop.condition.expression,TokenKind::OP_LAND);
        const auto* block=search_block(loop.body,1);
        const auto* success=block?search_if(block->items[0]):nullptr;
        if(!v||loop.condition.declaration||!guard||!sc_plain(guard)||!pair_bool(guard->facts->type)||
           !sc_read(guard->left,v,false,true)||!sc_guard(guard->right,TokenKind::OP_LT,v)||
           !success||!sc_atomic(success->condition.expression,Intrinsic::AtomicCompareExchangeN,v)||
           !sc_bit(inert_return(success->then_branch),true))return false;
        const auto* release=sc_.fn[SC::Drop];
        const auto& minus=release->body->body->items;
        if(minus.size!=3)return false;
        const auto* previous=sc_local(release,minus[0],true);
        const auto* trap=search_if(minus[1]);
        const auto* fail=trap?expected_binary(trap->condition.expression,TokenKind::OP_LOR):nullptr;
        if(!previous||!fail||!sc_plain(fail)||!pair_bool(fail->facts->type)||!sc_plain(fail->left)||
           !sc_read(slot_unary(fail->left,TokenKind::OP_LNOT),previous,false,true)||
           !sc_guard(fail->right,TokenKind::OP_GT,previous)||!sc_trap(trap->then_branch)||
           !sc_read(inert_return(minus[2]),previous,true,false,true))return false;
        return sc_.atomics==4;
    }
    bool sc_direct(const Expr* e,SC::Role role,const VariableEntity* receiver=nullptr) {
        const auto* x=e?e->facts:nullptr;
        const auto* f=sc_.fn[role];
        const unsigned qual=receiver?0u:unsigned(kImplicitThis);
        if(!x||e->kind!=ExprKind::Call||x->entity!=f||x->flags!=(kDirectCall|qual)||
           x->category!=ValueCategory::PRValue||!same_type(x->type,f->type->element)||
           (receiver?!pair_conversion(e,LvalueTransform::None,false):bool(x->conversion)))return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* a=call.callee;
        const auto* y=a?a->facts:nullptr;
        const auto* c=y?y->conversion:nullptr;
        if(!call.arguments.empty()||!y||y->entity!=f||y->flags!=(kBoundMember|qual)||
           y->category!=ValueCategory::PRValue||!same_type(y->type,f->type)||
           !c||c->form!=ConversionForm::Reference||!c->implicit_object||c->temporary||
           c->constructor||c->after||c->ambiguous||c->initialization)return false;
        if(!receiver)return expected_param_name(expected_id(a),f->name);
        if(a->kind!=ExprKind::Member)return false;
        const auto& m=static_cast<const MemberExpr&>(*a);
        return m.op==TokenKind::OP_DOT&&expected_param_name(m.member,f->name)&&
               sc_value(m.base,receiver,kImplicitThis)&&!m.base->facts->conversion;
    }
    bool sc_callback(const Stmt* stmt,const VariableEntity* action) {
        const auto* e=slot_expression(stmt);
        const auto* x=e?e->facts:nullptr;
        constexpr unsigned flags=kDependentUse|kValueDependentUse;
        if(!x||e->kind!=ExprKind::Call||x->flags!=flags||x->entity||x->conversion||
           x->category!=ValueCategory::PRValue||!IsVoid(x->type))return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        if(call.arguments.size!=1||!sc_value(call.callee,action,kImplicitThis)||
           !pair_conversion(call.callee,LvalueTransform::LvalueToRvalue,false))return false;
        const auto* a=call.arguments[0];
        const auto* argument=a?a->facts:nullptr;
        if(!argument||a->kind!=ExprKind::KeywordLiteral||
           static_cast<const KeywordLiteralExpr*>(a)->keyword!=TokenKind::KW_THIS||
           argument->flags!=flags||argument->entity||argument->category!=ValueCategory::PRValue||
           !same_type(alloc_pointee(argument->type),sc_.control->type)||
           !pair_conversion(a,LvalueTransform::None,true))return false;
        ++sc_.callbacks;
        return true;
    }
    const IfStmt* sc_branch(SC::Role role) {
        const auto& b=sc_.fn[role]->body->body->items;
        return b.size==1?search_if(b[0]):nullptr;
    }
    bool sc_last(const IfStmt* branch,const VariableEntity* count) {
        const auto* equal=branch?expected_binary(branch->condition.expression,TokenKind::OP_EQ):nullptr;
        return equal&&sc_plain(equal)&&pair_bool(equal->facts->type)&&
               sc_direct(equal->left,SC::Drop,count)&&sc_number(equal->right,1)&&int32(equal->right->facts->type);
    }
    bool sc_control_bodies() {
        const auto* keep=sc_branch(SC::Observe);
        if(!keep||!sc_plain(keep->condition.expression)||
           !sc_direct(slot_unary(keep->condition.expression,TokenKind::OP_LNOT),SC::Retain,sc_.observers)||
           !sc_trap(keep->then_branch))return false;
        const auto* forget=sc_branch(SC::Unobserve);
        const auto* release=sc_branch(SC::Release);
        if(!sc_last(forget,sc_.observers)||!sc_callback(forget->then_branch,sc_.reclaim)||
           !sc_last(release,sc_.strong))return false;
        const auto* block=search_block(release->then_branch,2);
        // Keep the implicit observer alive across concrete destruction.
        return block&&sc_callback(block->items[0],sc_.dispose)&&
            sc_direct(slot_expression(block->items[1]),SC::Unobserve)&&sc_.callbacks==2;
    }
    // NativeFunctionUse retains both default-construction sites. The
    // caller demand list has one node for the pair. Check both views
    // independently. Trap is a real builtin and not an owned function.
    bool sc_graph() {
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||!sc_.trap)return false;
        struct Edge {SC::Role from,to;unsigned sites;};
        constexpr Edge edges[]={
            {SC::Initialize,SC::Count,1},{SC::Drop,SC::Count,1},
            {SC::Control,SC::Initialize,2},{SC::Observe,SC::Retain,1},{SC::Observe,SC::Count,1},
            {SC::Unobserve,SC::Drop,1},{SC::Release,SC::Drop,1},{SC::Release,SC::Unobserve,1}
        };
        constexpr unsigned length=sizeof(edges)/sizeof(edges[0]);
        unsigned marks[length]{},in[SC::Count+1]{};
        for(const auto& edge:edges)in[edge.to]+=edge.sites;
        const auto owned=[&](const FunctionEntity* f) {
            return f&&(f->owner==sc_.word->scope||f->owner==sc_.control->scope);
        };
        const auto match=[&](const FunctionEntity* caller,const FunctionEntity* target) {
            for(unsigned i=0;i<length;++i)
                if(caller==sc_.fn[edges[i].from]&&
                   target==(edges[i].to==SC::Count?sc_.trap:sc_.fn[edges[i].to]))return i;
            return length;
        };
        unsigned sites=0;
        for(const auto& u:*uses) {
            if(!step(UINT32_MAX))return false;
            if(!owned(u.caller)&&!owned(u.target))continue;
            const unsigned i=match(u.caller,u.target);
            if(!u.call||i==length||++marks[i]>edges[i].sites)return false;
            ++sites;
        }
        unsigned links=0,cursors=0;
        for(unsigned i=0;i<SC::Count;++i) {
            const auto* f=sc_.fn[i];
            if(!step(UINT32_MAX)||!owned(f)||definitions_.contains(f)||template_patterns_.contains(f)||
               f->used||f->definition_demanded||f->odr_use_observations!=in[i]||
               bool(f->demand_node)!=bool(in[i]))return false;
            for(unsigned j=0;j<i;++j)if(f==sc_.fn[j])return false;
            const DemandList* last=nullptr;
            for(auto* link=f->demands;link;link=link->next) {
                if(!step(UINT32_MAX)||!link->call||!link->function)return false;
                last=link;
                const unsigned k=match(f,link->function);
                if(k==length||(links&(1u<<k)))return false;
                links|=1u<<k;
                if(link==link->function->demand_node)cursors|=1u<<edges[k].to;
            }
            if(last!=f->last_demand)return false;
        }
        for(unsigned i=0;i<length;++i)if(marks[i]!=edges[i].sites)return false;
        for(unsigned i=0;i<SC::Count;++i)if(bool(cursors&(1u<<i))!=bool(in[i]))return false;
        for(auto* n=graph_.root_demands;n;n=n->next)
            if(!step(UINT32_MAX)||owned(n->function))return false;
        for(auto* f:analyzer_.explicit_instantiations())if(!step(UINT32_MAX)||owned(f))return false;
        for(auto* v:analyzer_.demanded_variables())
            if(!step(UINT32_MAX)||!v||v->owner==sc_.word->scope||v->owner==sc_.control->scope)return false;
        if(links!=(1u<<length)-1||sites!=9)return false;
        for(const auto* f:sc_.fn)out_.dormant_count_functions.push_back(f);
        out_.dormant_count_limit=sc_.bound;
        out_.dormant_count_edges=sites;
        out_.dormant_count_links=length;
        out_.dormant_count_atomics=sc_.atomics;
        out_.dormant_count_callbacks=sc_.callbacks;
        out_.lookup_identity_checks+=SC::Count+sites+sc_.atomics+sc_.callbacks;
        return true;
    }
    bool sc_complete() {
        if(!sc_.word)return true;
        if(!sc_.control||!sc_.layout||!sc_init(sc_.fn[SC::Initialize],sc_.word)||
           !sc_init(sc_.fn[SC::Control],sc_.control)||!sc_atomic_bodies()||!sc_control_bodies()||
           !sc_graph())return false;
        return true;
    }

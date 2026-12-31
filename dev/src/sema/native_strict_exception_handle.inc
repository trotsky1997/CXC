// SPDX-License-Identifier: Apache-2.0
// Unused primary-exception handles. Establish an isolated typed call
// graph. Never infer safety of the EH ABI, runtime retention, throwing,
// capturing or handler activity from an unused set of definitions.
    struct ExceptionHandle {
        enum Role : unsigned {
            CountAbi,CurrentAbi,RetainAbi,DropAbi,RaiseAbi,
            Count,Hold,Default,Null,Copy,Move,Drop,Assign,Transfer,
            Exchange,Test,Equal,Swap,Current,Raise,Factory,Roles
        };
        const FunctionEntity* fn[Roles]{};
        const ClassEntity* cls=nullptr;
        const VariableEntity* field=nullptr;
        const Scope* api=nullptr;
        const FunctionEntity *current_friend=nullptr,*raise_friend=nullptr;
        unsigned next=CountAbi;
    } exc_;
    using EH=ExceptionHandle;
    bool exc_proto(const Binding* b,const FunctionEntity* f,const Scope* scope,
                   unsigned args,bool nothrow,bool noreturn=false) {
        if(!b||!f||!f->name||!binding_identity(b)||b->entity!=f||b->kind!=BindingKind::Function||
           b->declared_in!=scope||b->introduced_by_using||b->hidden||b->name!=f->name||f->owner!=scope||
           f->internal_linkage||f->is_static||f->implicit||f->explicit_object||f->is_virtual||
           f->is_constexpr||f->is_consteval||f->naked||f->always_inline||f->gnu_inline||f->unavailable||
           f->overloadable||f->builtin!=BuiltinFunction::None||f->allocation!=AllocationRole::None||
           f->nothrow!=nothrow||f->exception_spec!=nothrow||f->noreturn!=noreturn||f->noexcept_pending||
           f->instantiated||f->primary||PatternOf(f)||ArgumentsOf(f)||f->deleted||f->contracts||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->constraint_predicate||
           f->default_arguments||f->used||f->definition_demanded||f->denotes||f->odr_use_observations==UINT8_MAX||
           graph_.asm_label(f)||graph_.symbol_attributes(f)||graph_.throw_specification(f)||
           graph_.object_alias_index.find(f)!=PointerMap::kMissing||!checked_type(f->type))return false;
        const auto* t=f->type;
        if(t->kind!=TypeKind::Function||t->cv||t->variadic||t->param_count!=args||
           t->ref!=RefQualifier::None||!checked_type(t->element)||t->element->cv||
           t->target!=target_model::Target::Linux||!f->parameters||f->parameters->ellipsis||
           f->parameters->has_defaults||f->parameters->parameters.size!=args||(args&&!t->params))return false;
        for(unsigned i=0;i<args;++i)
            if(!checked_type(t->params[i])||t->params[i]->cv)return false;
        return true;
    }
    const FunctionEntity* exc_hook(const SimpleDecl& s,const Scope* scope,EH::Role role) {
        const bool raises=role==EH::RaiseAbi;
        const bool current=role==EH::CurrentAbi;
        const unsigned count=role>=EH::RetainAbi?1:0;
        const auto* a=s.attributes;
        if(s.decomposition||s.declarators.size!=1||s.specifiers.size!=1||bool(a)!=raises||
           !search_word(s.specifiers[0],role==EH::CountAbi?TokenKind::KW_INT:TokenKind::KW_VOID))return nullptr;
        if(a&&(a->kind!=AttributeKind::NoReturn||!a->standard||a->gnu||a->on_type||a->on_class||
               a->next||a->pack||a->expression))return nullptr;
        const auto& item=s.declarators[0];
        const auto* b=item.declared;
        const auto* f=function(b);
        const auto* d=item.declarator;
        if(!exc_proto(b,f,scope,count,!raises,raises)||!f->c_linkage||f->is_inline||f->templated||f->member||
           b->invisible||f->defaulted||f->is_operator||f->defined||f->body||f->scope||f->befriending||
           f->demands||f->last_demand||f->type->function_cv||f->type->dependence==2||
           !query_lookup(scope,f,false)||item.initializer||!d||d->abstract||d->attributes||d->nested||
           d->pack!=PackPosition::None||d->c_prototype_star||d->c_nested_type_attributes||
           !expected_param_name(d->name,f->name)||d->suffixes.size!=1||d->pointers.size!=unsigned(current))return nullptr;
        const auto& fn=d->suffixes[0];
        if(fn.kind!=DeclaratorSuffixKind::Function||fn.parameters!=f->parameters||
           fn.qualifiers.size!=unsigned(!raises)||
           (!raises&&(fn.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||
                      fn.qualifiers[0].has_operand||fn.qualifiers[0].noexcept_operand)))return nullptr;
        const auto* result=f->type->element;
        if(role==EH::CountAbi?!int32(result):current?!new_pointer(result):!IsVoid(result))return nullptr;
        if(count&&!new_pointer(f->type->params[0]))return nullptr;
        return f;
    }
    bool exception_abi(const LinkageDecl& n,const Scope* scope) {
        if(exc_.next!=EH::CountAbi||scope!=graph_.global||!tag_mode(scope)||grouped_observation_||
           !n.braced||n.language.length!=1||!n.language.text||*n.language.text!='C'||
           n.declarations.size!=EH::Count||!analyzer_.native_function_uses())return false;
        const FunctionEntity* hooks[EH::Count]{};
        for(unsigned i=0;i<EH::Count;++i) {
            const auto* d=n.declarations[i];
            if(!d||!step(d->location)||d->kind!=DeclKind::Simple)return false;
            hooks[i]=exc_hook(static_cast<const SimpleDecl&>(*d),scope,static_cast<EH::Role>(i));
            if(!hooks[i])return false;
            for(unsigned j=0;j<i;++j)if(hooks[j]==hooks[i])return false;
        }
        for(unsigned i=0;i<EH::Count;++i)exc_.fn[i]=hooks[i];
        exc_.next=EH::Count;
        return true;
    }
    bool exc_reference(const Type* t,bool cv=false,bool moving=false) {
        return t&&t->kind==(moving?TypeKind::RValueReference:TypeKind::LValueReference)&&!t->cv&&
            t->element&&t->element->cv==(cv?kConst:0)&&same_type(t->element->unqualified,exc_.cls->type);
    }
    bool exc_signature(const FunctionEntity* f,EH::Role role) {
        const auto* t=f->type;
        const auto* r=t->element;
        const auto* p=t->param_count?t->params[0]:nullptr;
        if(t->function_cv!=(role==EH::Test?kConst:0))return false;
        switch(role) {
        case EH::Count:return int32(r);
        case EH::Hold:return IsVoid(r)&&new_pointer(p);
        case EH::Default:case EH::Drop:return IsVoid(r);
        case EH::Null:return IsVoid(r)&&search_type(p,SearchType::Null);
        case EH::Copy:case EH::Move:
            return IsVoid(r)&&exc_reference(p,role==EH::Copy,role==EH::Move);
        case EH::Assign:case EH::Transfer:
            return f->is_operator&&f->operator_token==TokenKind::OP_ASS&&exc_reference(r)&&
                exc_reference(p,role==EH::Assign,role==EH::Transfer);
        case EH::Exchange:return IsVoid(r)&&exc_reference(p);
        case EH::Test:return pair_bool(r);
        case EH::Equal:return f->is_operator&&f->operator_token==TokenKind::OP_EQ&&pair_bool(r)&&
            exc_reference(p,true)&&exc_reference(t->params[1],true);
        case EH::Swap:return IsVoid(r)&&exc_reference(p)&&exc_reference(t->params[1]);
        case EH::Current:return same_type(r,exc_.cls->type);
        case EH::Raise:return IsVoid(r)&&same_type(p,exc_.cls->type);
        case EH::Factory:return same_type(r,exc_.cls->type)&&p&&p->kind==TypeKind::TemplateParameter;
        default:return false;
        }
    }
    bool exc_parameters(const FunctionEntity* f,EH::Role role) {
        const auto* b=f->scope->bindings;
        const auto* t=f->type;
        for(unsigned i=0;i<t->param_count;++i,b=b->next) {
            if(!b||b->kind!=BindingKind::Parameter||!b->entity||b->entity->owner!=f->scope||
               b->entity->kind!=EntityKind::Parameter||!same_type(b->type,b->entity->type)||
               !same_type(b->type,t->params[i]))return false;
            if(role==EH::Null) {
                if(b->name||b->declared_in)return false;
            }else if(!b->name||!exchange_parameter(f->scope,b,b->name,t->params[i]))return false;
        }
        return !b;
    }
    bool exc_definition(const Decl* d,EH::Role role) {
        const Binding* b=nullptr;
        const FunctionBody* body=nullptr;
        const Declarator* dec=nullptr;
        const Initializer* init=nullptr;
        const bool member=role>=EH::Hold&&role<=EH::Test;
        const bool ctor=role>=EH::Hold&&role<=EH::Move;
        const bool equal=role==EH::Equal;
        const bool defined_default=role==EH::Default;
        if(!d||!step(d->location))return false;
        if(ctor||role==EH::Drop||role==EH::Test) {
            if(d->kind!=DeclKind::SpecialMember)return false;
            const auto& item=static_cast<const SpecialMemberDecl&>(*d);
            if(item.attributes||item.definition==defined_default||bool(item.initializer)!=defined_default)return false;
            b=item.declared;body=&item.body;dec=item.declarator;init=item.initializer;
        }else {
            if(d->kind!=DeclKind::Function)return false;
            const auto& item=static_cast<const FunctionDecl&>(*d);
            if(item.attributes)return false;
            b=item.declared;body=&item.body;dec=item.declarator;
        }
        const auto* f=function(b);
        const auto* scope=member?exc_.cls->scope:exc_.api;
        const unsigned count=role==EH::Count||role==EH::Current||role==EH::Drop||role==EH::Test||
            defined_default?0u:role==EH::Swap||equal?2u:1u;
        const bool factory=role==EH::Factory;
        const bool friendly=equal||role==EH::Raise||role==EH::Current;
        if(!exc_proto(b,f,scope,count,role!=EH::Raise)||b->invisible!=equal||
           b->access!=(role==EH::Hold?Access::Private:Access::Public)||
           !explicit_abi_supported(f)||!f->defined||f->member!=member||f->inline_member!=(member||equal)||
           f->is_inline==factory||f->templated!=factory||f->c_linkage||f->defaulted!=defined_default||
           f->constructor!=ctor||f->destructor!=(role==EH::Drop)||f->is_explicit!=(role==EH::Hold||role==EH::Test)||
           bool(f->befriending)!=friendly||(friendly&&(f->befriending->entity!=exc_.cls||f->befriending->next))||
           !exc_signature(f,role)||!dec||dec->nested||dec->attributes||dec->abstract||dec->pack!=PackPosition::None||
           body->try_block||body->reserved_call||exc_.fn[role])return false;
        if(defined_default) {
            if(!init||init->kind!=InitializerKind::Default||init->expression||!init->arguments.empty()||
               f->body||f->scope||body->body||body->ctor_initializer||f->init_count||f->inits||
               f->definition_location||exc_.cls->default_constructor||exc_.cls->copy_constructor||exc_.cls->move_constructor||exc_.cls->copy_assignment||exc_.cls->move_assignment)return false;
        }else if(!f->scope||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||f->unanalyzed_body||
                 f->scope->parent!=(factory?f->template_parameters:equal?exc_.cls->scope:scope)||
                 !f->body||f->body!=body||!body->body||f->definition_location!=d->location+1||
                 !exc_parameters(f,role)||bool(body->ctor_initializer)!=(ctor&&role!=EH::Null)||
                 f->init_count!=unsigned(ctor)||bool(f->inits)!=ctor)return false;
        if(!member&&!equal) {
            // The free swap may coexist with the overloads in <utility>.
            unsigned seen=0;
            const auto* entry=graph_.names.find(scope,f->name);
            for(const auto* fn=entry?entry->functions:nullptr;fn;fn=fn->next) {
                if(!step(d->location))return false;
                if(function(fn->binding)==f)++seen;
                else if(role!=EH::Swap)return false;
            }
            if(seen!=1)return false;
        }
        exc_.fn[role]=f;
        return true;
    }
    bool exc_friend(const Decl* d,bool capture) {
        if(!d||d->kind!=DeclKind::Simple||!step(d->location))return false;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.attributes||s.decomposition||s.declarators.size!=1||s.specifiers.size!=2||
           !search_word(s.specifiers[0],TokenKind::KW_FRIEND))return false;
        const auto& item=s.declarators[0];
        const auto* b=item.declared;
        const auto* f=function(b);
        if(!f||!b||b->declared_in!=exc_.api||!b->invisible||b->hidden||b->introduced_by_using||
           !f->befriending||f->befriending->entity!=exc_.cls||f->befriending->next||!item.declarator||
           item.declarator->attributes||item.initializer||
           !expected_param_name(item.declarator->name,f->name))return false;
        (capture?exc_.current_friend:exc_.raise_friend)=f;
        return true;
    }
    bool exc_member(const ClassEntity* c,const Decl* d) {
        const auto* m=c->members;
        if(!m||!m->variable||m->access!=Access::Private||m->packed||m->bit_field||m->overlapping||
           m->variable->kind!=EntityKind::Variable||!d||d->kind!=DeclKind::Simple)return false;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.decomposition||s.attributes||s.declarators.size!=1||s.specifiers.size!=1||
           !search_word(s.specifiers[0],TokenKind::KW_VOID))return false;
        const auto& x=s.declarators[0];
        const auto* b=x.declared;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        const auto* e=v->name?graph_.names.find(c->scope,v->name):nullptr;
        if(!e||!b||b!=e->value||b->kind!=BindingKind::Variable||b->entity!=v||b->name!=v->name||
           b->declared_in!=c->scope||b->access!=Access::Private||b->introduced_by_using||!binding_identity(b)||
           v->owner!=c->scope||v->is_static||v->is_mutable||!v->member||v->data_member!=m||
           v->alignment_request||!x.initializer||v->member_initializer!=x.initializer||
           !checked_type(v->type)||!new_pointer(v->type)||x.initializer->kind!=InitializerKind::Assign||
           !null_new_result(x.initializer->expression,v->type)||
           !cast_reference_declarator(x.declarator,TokenKind::OP_STAR,false,false)||
           !expected_param_name(x.declarator->name,v->name))return false;
        exc_.field=v;
        return true;
    }
    bool exception_record(const ClassDecl& d,const Scope* home) {
        if(exc_.next!=EH::Hold||home!=exc_.api||d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        if(!w||w->key!=TokenKind::KW_CLASS||w->final||w->pack||w->attributes||w->storage||
           w->has_base_clause||!w->bases.empty()||!plain_name(w->name)||w->name->qualified()||
           w->members.size!=15||!slot_public(w->members[4]))return false;
        const auto* e=graph_.names.find(home,w->name->last().identifier);
        const auto* b=e&&e->tag==e->type&&!e->value?e->tag:nullptr;
        if(!b||b->kind!=BindingKind::Type||!b->entity||b->entity->kind!=EntityKind::Class||
           b->hidden||b->invisible||b->introduced_by_using||b->declared_in!=home||!binding_identity(b))return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        uint64_t size=0,align=0;
        if(c->owner!=home||c->name!=b->name||c->key!=w->key||c->templ||!c->complete||c->empty||c->anonymous||
           !c->scope||c->scope->entity!=c||c->scope->parent!=home||c->scope->kind!=ScopeKind::Class||
           c->scope->directives||c->pack||c->packed||c->may_alias||c->alignment_request||c->bases||c->base_count||
           c->inherits_constructors||!c->has_conversion_functions||c->dynamic||c->polymorphic||
           c->contains_volatile_or_union||c->member_count!=1||!c->members||c->members!=c->last_member||
           c->members->next||c->members->ordinal||!c->user_declared_constructor||!c->destructor||
           !checked_type(c->type)||c->type->target!=target_model::Target::Linux||!exc_member(c,w->members[0])||
           !analyzer_.object_layout(c->type,size,align)||size!=8||align!=8||c->members->offset)return false;
        exc_.cls=c;
        if(!exc_definition(w->members[1],EH::Hold)||!exc_friend(w->members[2],true)||!exc_friend(w->members[3],false))
            return false;
        for(unsigned i=5;i<15;++i)
            if(!exc_definition(w->members[i],static_cast<EH::Role>(EH::Default+i-5)))return false;
        if(c->destructor!=exc_.fn[EH::Drop]||exc_.fn[EH::Copy]->copy_kind!=CopyKind::CopyConstructor||
           exc_.fn[EH::Move]->copy_kind!=CopyKind::MoveConstructor||exc_.fn[EH::Assign]->copy_kind!=CopyKind::CopyAssignment||
           exc_.fn[EH::Transfer]->copy_kind!=CopyKind::MoveAssignment)return false;
        ++out_.object_layout_checks;
        exc_.next=EH::Swap;
        return true;
    }
    // These are typed expressions, including implicit member access.
    // Require exact lvalue, pointer and argument conversions. Address
    // arithmetic, overloaded operators and through-pointer calls cannot
    // enter this graph.
    bool exc_parameter(const Expr* e,const Binding* arg) {
        if(!e||e->kind!=ExprKind::Id||!arg||!arg->name||!step(e->location))return false;
        const auto* x=e->facts;
        const auto* t=arg->type;
        return x&&x->entity==arg->entity&&!x->flags&&x->category==ValueCategory::LValue&&
            same_type(x->type,reference(t)?t->element:t)&&expected_param_name(expected_id(e),arg->name);
    }
    enum class ExcUse { Write,Read,Argument,Guard };
    bool exc_field(const Expr* e,const Binding* base,ExcUse use) {
        if(!e||!step(e->location))return false;
        const auto* x=e->facts;
        const auto* v=exc_.field;
        if(!x||x->entity!=v||x->category!=ValueCategory::LValue||!checked_type(x->type)||
           !same_type(x->type->unqualified,v->type)||x->flags!=(base?0u:unsigned(kImplicitThis)))return false;
        if(base) {
            if(e->kind!=ExprKind::Member)return false;
            const auto& m=static_cast<const MemberExpr&>(*e);
            if(m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,v->name)||!exc_parameter(m.base,base)||
               m.base->facts->conversion||x->type->cv!=m.base->facts->type->cv)return false;
        }else if(e->kind!=ExprKind::Id||!expected_param_name(expected_id(e),v->name))return false;
        const auto* c=x->conversion;
        if(use==ExcUse::Write)return !c&&!x->type->cv;
        if(!pair_standard(c)||c->constructor||c->argument||c->rvalue_reference||c->first!=LvalueTransform::LvalueToRvalue||
           c->initialization!=(use==ExcUse::Argument))return false;
        if(use==ExcUse::Guard)return c->second==ValueConversion::PointerBoolean&&pair_bool(c->target);
        return c->second==ValueConversion::None&&same_type(c->result,v->type)&&same_type(c->target,v->type);
    }
    const CallExpr* exc_call(const Expr* e,EH::Role role,const Binding* object=nullptr) {
        const auto* fn=exc_.fn[role];
        const bool member=role==EH::Exchange;
        const bool implicit=member&&!object;
        if(!e||e->kind!=ExprKind::Call||!e->facts||!step(e->location))return nullptr;
        const auto* x=e->facts;
        if(x->entity!=fn||x->flags!=(implicit?kDirectCall|kImplicitThis:kDirectCall)||
           x->category!=ValueCategory::PRValue||!same_type(x->type,fn->type->element)||
           (IsVoid(x->type)?bool(x->conversion):!pair_conversion(e,LvalueTransform::None,true)))return nullptr;
        const auto* call=static_cast<const CallExpr*>(e);
        const auto* callee=call->callee;
        const auto* y=callee?callee->facts:nullptr;
        const unsigned flags=member?unsigned(kBoundMember)|(implicit?unsigned(kImplicitThis):0u):0u;
        if(!y||y->entity!=fn||y->flags!=flags||!same_type(y->type,fn->type)||
           y->category!=(member?ValueCategory::PRValue:ValueCategory::LValue)||
           call->arguments.size!=fn->type->param_count)return nullptr;
        if(member) {
            const auto* conv=y->conversion;
            if(!conv||conv->form!=ConversionForm::Reference||!conv->implicit_object||conv->temporary||
               conv->constructor||conv->after||conv->ambiguous||conv->initialization)return nullptr;
        }else if(y->conversion)return nullptr;
        if(object) {
            if(callee->kind!=ExprKind::Member)return nullptr;
            const auto& m=static_cast<const MemberExpr&>(*callee);
            if(m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,fn->name)||!exc_parameter(m.base,object)||
               m.base->facts->conversion)return nullptr;
        }else if(callee->kind!=ExprKind::Id||!expected_param_name(expected_id(callee),fn->name))return nullptr;
        return call;
    }
    bool exc_guard(const FunctionEntity* fn,EH::Role role) {
        const auto& body=fn->body->body->items;
        const auto* test=body.size==1?inert_branch(body[0]):nullptr;
        if(!test||!exc_field(test->condition.expression,nullptr,ExcUse::Guard))return false;
        const auto* call=exc_call(slot_expression(test->then_branch),role);
        return call&&exc_field(call->arguments[0],nullptr,ExcUse::Argument);
    }
    const BinaryExpr* exc_write(const Stmt* statement,const Binding* to) {
        const auto* e=slot_expression(statement);
        const auto* set=expected_binary(e,TokenKind::OP_ASS,ExprKind::Assign);
        const auto* x=set?set->facts:nullptr;
        return x&&set==e&&!x->flags&&!x->entity&&!x->conversion&&x->category==ValueCategory::LValue&&
            same_type(x->type,exc_.field->type)&&exc_field(set->left,to,ExcUse::Write)?set:nullptr;
    }
    bool exc_construct(EH::Role role) {
        const auto* fn=exc_.fn[role];
        const auto& info=fn->inits[0];
        const auto& body=fn->body->body->items;
        if(info.member!=exc_.cls->members||info.base||info.constructor||info.parameter_copy||info.forwards||
           info.inner||info.inner_count||info.designated!=(role!=EH::Null))return false;
        if(role==EH::Null)return body.empty()&&info.default_initializer==exc_.field->member_initializer&&!info.mem_initializer;
        const auto* init=fn->body->ctor_initializer;
        if(!init||init->initializers.size!=1||info.default_initializer)return false;
        const auto& m=init->initializers[0];
        if(info.mem_initializer!=&m||m.braced||m.list||m.pack||m.arguments.size!=1||
           !expected_param_name(m.name,exc_.field->name))return false;
        const auto* arg=fn->scope->bindings;
        if(role==EH::Hold)return body.empty()&&new_argument(m.arguments[0],arg,false);
        if(!exc_field(m.arguments[0],arg,ExcUse::Argument))return false;
        if(role==EH::Copy)return exc_guard(fn,EH::RetainAbi);
        const auto* clear=body.size==1?exc_write(body[0],arg):nullptr;
        return clear&&null_new_result(clear->right,exc_.field->type);
    }
    bool exc_tests() {
        const auto* test=exc_.fn[EH::Test];
        const auto* equal=exc_.fn[EH::Equal];
        const auto* lhs=equal->scope->bindings;
        for(const auto* f:{test,equal}) {
            const auto& body=f->body->body->items;
            const auto* cmp=body.size==1?expected_binary(inert_return(body[0]),f==test?TokenKind::OP_NE:TokenKind::OP_EQ):nullptr;
            if(!cmp||!cmp->facts||cmp->facts->flags||cmp->facts->entity||!pair_bool(cmp->facts->type)||
               !pair_conversion(cmp,LvalueTransform::None,true)||!exc_field(cmp->left,f==test?nullptr:lhs,ExcUse::Read))
                return false;
            if(f==equal) {
                if(!exc_field(cmp->right,lhs->next,ExcUse::Read))return false;
            }else {
                const auto* e=cmp->right;
                if(!e||e->kind!=ExprKind::KeywordLiteral||static_cast<const KeywordLiteralExpr*>(e)->keyword!=TokenKind::KW_NULLPTR||
                   !e->facts||e->facts->flags||!search_type(e->facts->type,SearchType::Null))return false;
                const auto* c=e->facts->conversion;
                if(!pair_standard(c)||c->first!=LvalueTransform::None||c->second!=ValueConversion::NullPointer||
                   c->initialization||c->constructor||c->argument||!same_type(c->target,exc_.field->type))return false;
            }
        }
        return true;
    }
    bool exc_binds(const Expr* e,bool moving=false,bool cv=false) {
        const auto* c=e&&e->facts?e->facts->conversion:nullptr;
        return c&&c->form==ConversionForm::Reference&&c->first==LvalueTransform::None&&
            c->second==ValueConversion::None&&c->initialization&&!c->implicit_object&&!c->temporary&&
            !c->function_lvalue&&!c->ambiguous&&!c->after&&!c->constructor&&!c->argument&&
            c->rvalue_reference==moving&&exc_reference(c->target,cv,moving);
    }
    const Binding* exc_local(const FunctionEntity* f,const Stmt* statement,EH::Role role) {
        const auto* d=slot_declaration(statement);
        if(!d||d->kind!=DeclKind::Simple||!step(d->location))return nullptr;
        const auto& item=static_cast<const SimpleDecl&>(*d);
        if(item.attributes||item.decomposition||item.declarators.size!=1||item.specifiers.size!=1)return nullptr;
        const auto& x=item.declarators[0];const auto* init=x.initializer;
        const auto* b=x.declared;const auto* owner=b?b->declared_in:nullptr;
        if(!b||!owner||owner->kind!=ScopeKind::Block||!enclosing_scope(f->scope,owner)||!binding_identity(b)||
           !b->entity||b->entity->kind!=EntityKind::Variable||b->kind!=BindingKind::Variable||
           b->entity->owner!=owner||!automatic(b->entity)||!b->name||b->name!=b->entity->name||
           !init||init->array_copy||!x.declarator||!expected_param_name(x.declarator->name,b->name))return nullptr;
        const auto* entry=graph_.names.find(owner,b->name);
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!entry||entry->value!=b||!v->defined||v->is_constexpr||v->is_inline||v->is_mutable||
           v->alignment_request||v->is_static||v->is_thread_local||v->member||v->is_extern)return nullptr;
        if(role==EH::Exchange) {
            if(!search_word(item.specifiers[0],TokenKind::KW_VOID)||
               !cast_reference_declarator(x.declarator,TokenKind::OP_STAR,false,false)||
               !new_pointer(v->type)||v->constructor||init->kind!=InitializerKind::Assign||
               !init->arguments.empty()||!exc_field(init->expression,nullptr,ExcUse::Argument))return nullptr;
        }else {
            const bool move=role==EH::Transfer;
            if(!view_named(item.specifiers[0],exc_.cls->name)||!search_scalar_declarator(x.declarator)||
               !same_type(v->type,exc_.cls->type)||v->constructor!=exc_.fn[move?EH::Move:EH::Copy]||
               init->kind!=InitializerKind::Parenthesized||init->expression||init->arguments.size!=1)return nullptr;
            const auto* e=init->arguments[0];
            if(!exc_binds(e,move,!move))return nullptr;
            if(move) {
                if(e->kind!=ExprKind::Cast||e->facts->flags!=kReferenceCast||
                   e->facts->category!=ValueCategory::XValue||!exc_reference(e->facts->target,false,true)||
                   e->facts->entity!=f->scope->bindings->entity)return nullptr;
                const auto& cast=static_cast<const CastExpr&>(*e);
                if(cast.cast!=TokenKind::KW_STATIC_CAST||!cast.operand||!cast.operand->facts||
                   cast.operand->facts->conversion)return nullptr;
                e=cast.operand;
            }
            if(!exc_parameter(e,f->scope->bindings))return nullptr;
        }
        return b;
    }
    bool exc_exchange() {
        const auto* f=exc_.fn[EH::Exchange];const auto* other=f->scope->bindings;
        const auto& body=f->body->body->items;
        if(body.size!=3)return false;
        const auto* tmp=exc_local(f,body[0],EH::Exchange);
        const auto* receive=exc_write(body[1],nullptr);
        const auto* publish=exc_write(body[2],other);
        return tmp&&receive&&publish&&exc_field(receive->right,other,ExcUse::Argument)&&
            new_argument(publish->right,tmp,false);
    }
    bool exc_self(const Expr* e,bool cv) {
        if(!e||e->kind!=ExprKind::KeywordLiteral||!e->facts||
           static_cast<const KeywordLiteralExpr*>(e)->keyword!=TokenKind::KW_THIS)return false;
        const auto* x=e->facts;
        if(x->entity||(x->flags&~(kDependentUse|kValueDependentUse))||
           x->category!=ValueCategory::PRValue||!same_type(alloc_pointee(x->type),exc_.cls->type))return false;
        if(!cv)return pair_conversion(e,LvalueTransform::None,false);
        // The copy-assignment guard compares this with a const H*.
        const auto* c=x->conversion;
        return c&&c->form==ConversionForm::Standard&&c->qualification&&!c->initialization&&
            c->first==LvalueTransform::None&&c->second==ValueConversion::None&&!c->constructor&&!c->argument&&
            !c->after&&!c->implicit_object&&!c->temporary&&!c->ambiguous&&!c->function_lvalue&&
            !c->array_list&&!c->initializer_list&&!c->rvalue_reference&&
            c->c_array_extension==CArrayPointerExtension::None&&same_type(c->target,c->result)&&
            same_type(alloc_pointee(c->result,false,true),exc_.cls->type);
    }
    bool exc_assignment(EH::Role role) {
        const auto* f=exc_.fn[role];
        const auto* source=f->scope->bindings;
        const auto& body=f->body->body->items;
        const auto* i=body.size==2?inert_branch(body[0]):nullptr;
        const auto* cmp=i?expected_binary(i->condition.expression,TokenKind::OP_NE):nullptr;
        if(!cmp||!cmp->facts||cmp->facts->entity||!pair_bool(cmp->facts->type)||
           (cmp->facts->flags&~(kDependentUse|kValueDependentUse))||
           !pair_conversion(cmp,LvalueTransform::None,false)||!exc_self(cmp->left,role==EH::Assign))return false;
        const auto* ptr=cmp->right;
        const auto* arg=slot_unary(ptr,TokenKind::OP_AMP);
        if(!arg||!exc_parameter(arg,source)||arg->facts->conversion||!ptr->facts||ptr->facts->entity||
           ptr->facts->flags||!same_type(alloc_pointee(ptr->facts->type,false,role==EH::Assign),exc_.cls->type)||
           !pair_conversion(ptr,LvalueTransform::None,false))return false;
        const auto* block=search_block(i->then_branch,2);
        if(!block)return false;
        const auto* tmp=exc_local(f,block->items[0],role);
        const auto* call=exc_call(slot_expression(block->items[1]),EH::Exchange);
        if(!tmp||!call||!exc_parameter(call->arguments[0],tmp)||!exc_binds(call->arguments[0]))return false;
        const auto* ret=inert_return(body[1]);
        const auto* self=slot_unary(ret,TokenKind::OP_STAR);
        return self&&exc_self(self,false)&&exc_binds(ret)&&ret->facts->category==ValueCategory::LValue&&
            !(ret->facts->flags&~(kDependentUse|kValueDependentUse))&&same_type(ret->facts->type,exc_.cls->type);
    }
    bool exception_bridge(const FunctionDecl& d,const FunctionEntity* f,const Scope* home) {
        if(!f||!f->is_inline||!tag_mode(home)||home->parent!=graph_.global||home->directives||
           (exc_.next!=EH::Count&&(exc_.next<EH::Swap||exc_.next>EH::Raise||home!=exc_.api)))return false;
        const auto role=static_cast<EH::Role>(exc_.next);
        if(role==EH::Count)exc_.api=home;
        if((role==EH::Current&&f!=exc_.current_friend)||(role==EH::Raise&&f!=exc_.raise_friend)||
           !exc_definition(&d,role))return false;
        ++exc_.next;
        return true;
    }
    bool exception_factory(const TemplateDecl& t,const Scope* home) {
        if(exc_.next!=EH::Factory||home!=exc_.api||!t.declaration||t.declaration->kind!=DeclKind::Function||
           !t.parameters||TemplateConstraint(t)||!exc_definition(t.declaration,EH::Factory))return false;
        const auto* f=exc_.fn[EH::Factory];
        if(!probe_head(t,HeadOf(f),f->template_parameters,home))return false;
        ++exc_.next;
        return true;
    }
    bool exc_factory_body() {
        const auto* f=exc_.fn[EH::Factory];
        const auto* current=exc_.fn[EH::Current];
        const auto* h=HeadOf(f);
        if(!h||h->count!=1||!h->parameters||!h->parameters[0]||h->trailing_pack!=1||
           !same_type(h->parameters[0]->type,f->type->params[0])||!f->template_parameters||
           f->template_parameters->parent!=exc_.api)return false;
        const auto& body=f->body->body->items;
        if(body.size!=1||!body[0]||body[0]->kind!=StmtKind::Try)return false;
        const auto& t=static_cast<const TryStmt&>(*body[0]);
        if(!t.body||t.body->items.size!=1||!t.body->items[0]||t.body->items[0]->kind!=StmtKind::Throw||
           t.handlers.size!=1||!t.handlers[0].body||t.handlers[0].body->items.size!=1)return false;
        const auto& ex=t.handlers[0].exception;
        if(!ex.ellipsis||!ex.specifiers.empty()||ex.declarator||ex.type||ex.declared)return false;
        const auto* e=static_cast<const ValueStmt*>(t.body->items[0])->value;
        if(!e||e->facts||e->kind!=ExprKind::Cast)return false;
        const auto& cast=static_cast<const CastExpr&>(*e);
        const auto* id=h->parameters[0]->name;
        if(!id||cast.cast!=TokenKind::KW_STATIC_CAST||!expected_written_ref(cast.type,id,true)||
           !cast.operand||cast.operand->facts||!expected_param_name(expected_id(cast.operand),f->scope->bindings->name))
            return false;
        const auto* call=alloc_call(inert_return(t.handlers[0].body->items[0]),0);
        return call&&slot_object_call(call,current->name)&&
            element_lookup(f->scope,exc_.api,current->name,call->location);
    }
    bool exc_bridges() {
        for(auto role:{EH::Count,EH::Swap,EH::Current,EH::Raise})
            if(exc_.fn[role]->body->body->items.size!=1)return false;
        const auto* count=exc_.fn[EH::Count];
        if(!exc_call(inert_return(count->body->body->items[0]),EH::CountAbi))return false;
        const auto* exchange=exc_.fn[EH::Swap];
        const auto* a=exchange->scope->bindings;
        const auto* swap=exc_call(slot_expression(exchange->body->body->items[0]),EH::Exchange,a);
        if(!swap||!exc_parameter(swap->arguments[0],a->next)||!exc_binds(swap->arguments[0]))return false;
        const auto* current=exc_.fn[EH::Current];
        const auto* ret=inert_return(current->body->body->items[0]);
        if(!ret||ret->kind!=ExprKind::FunctionalCast||!ret->facts||ret->facts->entity!=exc_.fn[EH::Hold]||
           ret->facts->flags||ret->facts->category!=ValueCategory::PRValue||
           !same_type(ret->facts->type,exc_.cls->type)||!pair_conversion(ret,LvalueTransform::None,true))return false;
        const auto& make=static_cast<const FunctionalCastExpr&>(*ret);
        if(make.list()||make.type.size!=1||!view_named(make.type[0],exc_.cls->name)||
           make.arguments.size!=1||!exc_call(make.arguments[0],EH::CurrentAbi))return false;
        const auto* raise=exc_.fn[EH::Raise];
        const auto* call=exc_call(slot_expression(raise->body->body->items[0]),EH::RaiseAbi);
        return call&&exc_field(call->arguments[0],raise->scope->bindings,ExcUse::Argument);
    }
    // Each checked body contributes exactly these resolved edges. Record
    // original uses *and* their per-epoch deduplicated demand nodes.
    // The two assignment operators have independent member epochs; the
    // free exchange and the other free functions share the root epoch.
    bool exc_graph() {
        struct Edge {EH::Role caller,target;};
        constexpr Edge edges[]={
            {EH::Count,EH::CountAbi},{EH::Current,EH::CurrentAbi},{EH::Current,EH::Hold},
            {EH::Raise,EH::RaiseAbi},{EH::Copy,EH::RetainAbi},{EH::Drop,EH::DropAbi},
            {EH::Assign,EH::Copy},{EH::Assign,EH::Exchange},{EH::Transfer,EH::Move},
            {EH::Transfer,EH::Exchange},{EH::Swap,EH::Exchange}
        };
        constexpr unsigned count=sizeof(edges)/sizeof(edges[0]);
        unsigned observations[EH::Roles]{};
        for(const auto& edge:edges)++observations[edge.target];
        for(unsigned i=0;i<EH::Roles;++i) {
            const auto* f=exc_.fn[i];
            if(!f||!step(UINT32_MAX)||definitions_.contains(f)||template_patterns_.contains(f)||
               f->used||f->definition_demanded||f->odr_use_observations!=observations[i]||
               bool(f->demand_node)!=bool(observations[i]))return false;
            for(unsigned j=0;j<i;++j)if(f==exc_.fn[j])return false;
        }
        const auto role=[&](const FunctionEntity* f) {
            if(!f)return EH::Roles;
            for(unsigned i=0;i<EH::Roles;++i)if(f==exc_.fn[i])return static_cast<EH::Role>(i);
            return EH::Roles;
        };
        const auto related=[&](const FunctionEntity* f) {
            return f&&(f->owner==exc_.cls->scope||f->primary==exc_.fn[EH::Factory]||
                PatternOf(f)==exc_.fn[EH::Factory]||role(f)!=EH::Roles);
        };
        unsigned seen=0,lists=0,cursors=0;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses)return false;
        for(const auto& use:*uses) {
            if(!step(UINT32_MAX))return false;
            if(!related(use.caller)&&!related(use.target))continue;
            if(!use.call)return false;
            const auto from=role(use.caller),to=role(use.target);
            unsigned i=0;
            while(i<count&&(edges[i].caller!=from||edges[i].target!=to))++i;
            if(i==count||(seen&(1u<<i)))return false;
            seen|=1u<<i;
        }
        if(seen!=(1u<<count)-1)return false;
        const auto demand_list=[&](const FunctionEntity* caller,const DemandList* n) {
            const DemandList* last=nullptr;
            for(;n;n=n->next) {
                if(!step(UINT32_MAX)||!n->function)return false;
                last=n;
                if(!caller&&!related(n->function))continue;
                if(!n->call)return false;
                unsigned i=0;
                for(;i<count;++i) {
                    const auto* src=exc_.fn[edges[i].caller];
                    if((src->member?src:nullptr)==caller&&exc_.fn[edges[i].target]==n->function)break;
                }
                if(i==count||(lists&(1u<<i)))return false;
                lists|=1u<<i;
                if(n==n->function->demand_node)cursors|=1u<<edges[i].target;
            }
            return !caller||caller->last_demand==last;
        };
        if(!demand_list(nullptr,graph_.root_demands))return false;
        for(const auto* f:exc_.fn)if(!demand_list(f,f->demands))return false;
        for(unsigned i=0;i<EH::Roles;++i)
            if(bool(cursors&(1u<<i))!=bool(observations[i]))return false;
        for(const auto* f:analyzer_.explicit_instantiations())if(!step(UINT32_MAX)||related(f))return false;
        if(lists!=seen||!NativeStrictTemplateAudit::no_function_requests(analyzer_,exc_.fn[EH::Factory],budget_))
            return false;
        for(const auto* f:exc_.fn)out_.dormant_exception_functions.push_back(f);
        out_.dormant_exception_edges=count;
        out_.lookup_identity_checks+=EH::Roles;
        return true;
    }
    bool audit_exception_handle() {
        if(!exc_.next)return true;
        if(exc_.next!=EH::Roles)return false;
        for(const auto role:{EH::Hold,EH::Null,EH::Copy,EH::Move})
            if(!exc_construct(role))return false;
        return exc_guard(exc_.fn[EH::Drop],EH::DropAbi)&&exc_tests()&&exc_exchange()&&
            exc_assignment(EH::Assign)&&exc_assignment(EH::Transfer)&&exc_bridges()&&exc_factory_body()&&exc_graph();
    }

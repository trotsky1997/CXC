// SPDX-License-Identifier: Apache-2.0
// A placement token, a bounded byte store and two dependent primaries.
// This pass validates their declaration graph only. It never instantiates
// T, treats a static assertion as true for T, or creates a live region.
    struct Slot {
        const ClassEntity *address=nullptr,*guard=nullptr,*store=nullptr,*owner=nullptr;
        const VariableEntity *pointer=nullptr,*valid=nullptr,*bytes=nullptr;
        const FunctionEntity *place=nullptr,*release=nullptr;
        const FunctionEntity *make=nullptr,*drop=nullptr;
        const Identifier* owner_parameter=nullptr;
        const Type* construct_parameter=nullptr;
        bool dependent_formation=false;
        std::unordered_set<const FunctionEntity*> methods;
    } slot_;

    const VariableEntity* slot_field(const ClassEntity* c,const Decl* d,const DataMember* m,
                                     Access access,bool aligned=false) {
        if(!m||!m->variable||m->access!=access||m->packed||m->bit_field||m->overlapping||
           m->variable->kind!=EntityKind::Variable||!d||d->kind!=DeclKind::Simple)return nullptr;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.decomposition||s.declarators.size!=1||bool(s.attributes)!=aligned)return nullptr;
        if(aligned&&(s.attributes->next||s.attributes->kind!=AttributeKind::Alignas||
                     s.attributes->pack||s.attributes->gnu))return nullptr;
        const auto& x=s.declarators[0];
        const auto* b=x.declared;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        const auto* e=v->name?graph_.names.find(c->scope,v->name):nullptr;
        if(!e||!b||b!=e->value||b->kind!=BindingKind::Variable||b->entity!=v||b->name!=v->name||
           b->declared_in!=c->scope||b->access!=access||b->introduced_by_using||!binding_identity(b)||
           v->owner!=c->scope||v->is_static||v->is_mutable||!v->member||v->data_member!=m||
           v->alignment_request!=(aligned?16u:0u)||v->member_initializer||x.initializer||
           !checked_type(v->type)||v->type->cv||!x.declarator||x.declarator->attributes||
           !expected_param_name(x.declarator->name,v->name))return nullptr;
        return v;
    }
    bool slot_operator(const FunctionDecl& d,const FunctionEntity* f,const Binding* arg,bool alloc) {
        if(f->operator_array||!same_type(arg->type,slot_.address->type))return false;
        const auto& items=d.body.body->items;
        if(!alloc) {
            if(!items.empty()||slot_.release)return false;
            slot_.release=f;return true;
        }
        if(items.size!=1||slot_.place||!arg->name)return false;
        const auto* e=inert_return(items[0]);
        if(!e||e->kind!=ExprKind::Member||!e->facts||!step(e->location)||
           e->facts->flags||e->facts->entity!=slot_.pointer||e->facts->category!=ValueCategory::LValue||
           !same_type(e->facts->type,slot_.pointer->type)||!same_type(e->facts->type,f->type->element)||
           !pair_conversion(e,LvalueTransform::LvalueToRvalue,true))return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        const auto* p=m.base;
        if(m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,slot_.pointer->name)||
           !p||p->kind!=ExprKind::Id||!p->facts||p->facts->flags||p->facts->conversion||
           p->facts->category!=ValueCategory::LValue||p->facts->entity!=arg->entity||
           !same_type(p->facts->type,arg->type)||!expected_param_name(expected_id(p),arg->name))return false;
        slot_.place=f;return true;
    }

    // Each member has a bound declaration. A definition is either a deleted
    // special operation, the empty concrete constructor, or part of a
    // deferred template. No other concrete method body can enter this set.
    const FunctionEntity* unused_storage_method(const ClassEntity* c,const Decl* item,bool deleted) {
        if(!item||!step(item->location))return nullptr;
        const auto* td=item->kind==DeclKind::Template?static_cast<const TemplateDecl*>(item):nullptr;
        if(td) {
            if(!td->parameters||!td->declaration||TemplateConstraint(*td))return nullptr;
            item=td->declaration;
        }
        const Binding* b=nullptr;
        const FunctionBody* body=nullptr;
        const Initializer* init=nullptr;
        if(item->kind==DeclKind::SpecialMember) {
            const auto& d=static_cast<const SpecialMemberDecl&>(*item);
            if(td||d.attributes||d.definition==deleted)return nullptr;
            b=d.declared;body=&d.body;init=d.initializer;
        }else if(item->kind==DeclKind::Function) {
            const auto& d=static_cast<const FunctionDecl&>(*item);
            if(deleted||d.attributes)return nullptr;
            b=d.declared;body=&d.body;
        }else if(deleted&&!td&&item->kind==DeclKind::Simple) {
            const auto& d=static_cast<const SimpleDecl&>(*item);
            if(d.attributes||d.decomposition||d.declarators.size!=1)return nullptr;
            b=d.declarators[0].declared;init=d.declarators[0].initializer;
        }else return nullptr;
        const auto* f=function(b);
        if(!f||!b||b->kind!=BindingKind::Function||b->access!=Access::Public||b->entity!=f||
           b->declared_in!=c->scope||b->hidden||b->invisible||b->introduced_by_using||!binding_identity(b)||
           !f->member||f->owner!=c->scope||f->implicit||f->is_virtual||f->explicit_object||!f->defined||
           f->deleted!=deleted||f->defaulted||f->is_consteval||f->used||f->definition_demanded||
           f->odr_use_observations||f->demand_node||f->demands||f->last_demand||f->instantiated||
           f->primary||f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||
           f->templated!=bool(td)||f->constraint_predicate||f->contracts||f->default_arguments||
           f->befriending||f->c_linkage||f->noexcept_pending||!explicit_abi_supported(f)||
           graph_.symbol_attributes(f)||!checked_type(f->type)||f->type->kind!=TypeKind::Function||
           f->type->variadic||f->type->param_count>1)return nullptr;
        if(deleted) {
            if(!init||init->kind!=InitializerKind::Delete||init->expression||!init->arguments.empty()||
               f->deletion_diagnostic||f->body||f->scope||f->is_static||f->type->param_count!=1)return nullptr;
        }else if(init||!body||body->try_block||body->reserved_call||!body->body||f->body!=body||
                 !f->is_inline||!f->inline_member||!f->nothrow||!f->scope||f->scope->entity!=f||
                 f->scope->kind!=ScopeKind::Function||body->body->items.size>5||
                 (!f->constructor&&body->ctor_initializer))return nullptr;
        if(td) {
            const auto* head=HeadOf(f);
            if(!head||!head->parameters||!head->count||head->count>2||head->argument_defaults||
               !f->template_parameters||f->template_parameters->parent!=c->scope||
               f->scope->parent!=f->template_parameters||head->count!=td->parameters->parameters.size||
               !NativeStrictTemplateAudit::unconstrained(analyzer_,head))return nullptr;
            for(unsigned j=0;j<head->count;++j) {
                const auto* p=head->parameters[j];const auto* a=td->parameters->parameters[j];
                if(!a||!p||!p->name||a->name!=p->name||a->kind!=TemplateParameterKind::Type||
                   a->pack!=p->pack||a->pack!=(j>=head->trailing_pack)||a->default_value||a->default_type||
                   p->index!=j||p->non_type||p->template_template||p->owner!=f->template_parameters||
                   !checked_type(p->type)||p->type->kind!=TypeKind::TemplateParameter||
                   (head->defaults&&head->defaults[j])||(head->default_values&&head->default_values[j]))return nullptr;
            }
        }
        return f;
    }
    const FunctionEntity* slot_method(const ClassEntity* c,const Decl* item,bool deleted=false) {
        const auto* f=unused_storage_method(c,item,deleted);
        return f&&slot_.methods.insert(f).second?f:nullptr;
    }
    bool slot_immobile(const ClassEntity* c,const ClassSpecifier* w,unsigned index,const Identifier* field) {
        const auto* ctor=slot_method(c,w->members[index]);
        if(!ctor||!ctor->constructor||ctor->type->param_count||!ctor->body->body->items.empty())return false;
        const auto* init=ctor->body->ctor_initializer;
        if(field) {
            if(!init||init->initializers.size!=1)return false;
            const auto& m=init->initializers[0];
            if(!expected_param_name(m.name,field)||m.braced||m.pack||m.arguments.size!=1||!m.arguments[0]||
               m.arguments[0]->kind!=ExprKind::KeywordLiteral||
               static_cast<const KeywordLiteralExpr*>(m.arguments[0])->keyword!=TokenKind::KW_NULLPTR)return false;
        }else if(init)return false;
        for(unsigned j=0;j<4;++j) {
            const auto* f=slot_method(c,w->members[index+1+j],true);
            if(!f||!f->type->params)return false;
            const auto* arg=f->type->params[0];
            if(!arg||arg->kind!=(j<2?TypeKind::LValueReference:TypeKind::RValueReference)||
               !arg->element||arg->element->cv!=(j<2?kConst:0)||ClassOf(arg->element)!=c)return false;
            if(j%2) {
                const auto* r=f->type->element;
                if(!f->is_operator||f->operator_token!=TokenKind::OP_ASS||!r||
                   r->kind!=TypeKind::LValueReference||!same_type(r->element,c->type))return false;
            }else if(!f->constructor)return false;
        }
        return true;
    }

    // Tie the dependent move/destruction and forwarding expressions to
    // the previously checked declaration of declval. Never evaluate them.
    const FunctionEntity* slot_reference(const Expr* e,const Identifier* type,bool move) {
        const auto* rt=slot_.address->owner->parent;
        if(!move)return expected_written_declval(e,rt,type,false);
        if(!rt||!rt->entity||!rt->parent||!rt->parent->entity||!e||e->kind!=ExprKind::Call||e->facts)return nullptr;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* n=expected_id(call.callee);
        if(!call.arguments.empty()||!n||n->global||n->dependent_qualifier||n->components.size!=3)return nullptr;
        for(unsigned i=0;i<2;++i) {
            const auto& x=n->components[i];
            if(x.kind!=NameComponentKind::Identifier||x.template_keyword||x.has_arguments||
               x.identifier!=(i?rt:rt->parent)->entity->name)return nullptr;
        }
        const auto& id=n->last();
        if(id.kind!=NameComponentKind::Identifier||id.template_keyword||!id.has_arguments||
           id.arguments.size!=1||id.arguments[0].pack||id.arguments[0].expression)return nullptr;
        const auto* t=id.arguments[0].type;
        if(!t||t->specifiers.size!=1||t->specifiers[0].kind!=DeclSpecKind::Name||
           !expected_param_name(t->specifiers[0].name,type)||
           !cast_reference_declarator(t->declarator,TokenKind::OP_LAND,true,false))return nullptr;
        const auto* v=graph_.names.find(rt,id.identifier);
        if(!v||!v->functions||v->functions->next)return nullptr;
        const auto* fn=function(v->functions->binding);
        if(!fn||!template_patterns_.contains(fn)||fn->owner!=rt||fn->defined||fn->member||
           fn->body||!fn->nothrow||!fn->type||fn->type->kind!=TypeKind::Function||
           fn->type->param_count||fn->type->variadic)return nullptr;
        const auto* head=HeadOf(fn);const auto* r=fn->type->element;
        return head&&head->count==1&&head->parameters&&r&&r->kind==TypeKind::RValueReference&&
            same_type(r->element,head->parameters[0]->type)?fn:nullptr;
    }
    static const Expr* slot_destructor(const Expr* e,const Identifier* type,bool pointer) {
        if(!e||e->kind!=ExprKind::Call||e->facts)return nullptr;
        const auto& call=static_cast<const CallExpr&>(*e);
        if(!call.arguments.empty()||!call.callee||call.callee->kind!=ExprKind::Member)return nullptr;
        const auto& access=static_cast<const MemberExpr&>(*call.callee);
        const auto* n=access.member;
        if(access.op!=(pointer?TokenKind::OP_ARROW:TokenKind::OP_DOT)||!n||n->global||n->components.size!=1||
           n->last().kind!=NameComponentKind::Destructor||n->last().destructor_decltype||
           n->last().has_arguments||n->last().identifier!=type)return nullptr;
        return access.base;
    }
    static const Expr* slot_expression(const Stmt* s) {
        if(!s||s->kind!=StmtKind::Expression)return nullptr;
        const auto* stmt=static_cast<const ExpressionStmt*>(s);
        return !stmt->contract_assertion?stmt->expression:nullptr;
    }
    bool slot_guard(const ClassSpecifier* w,const ClassEntity* c) {
        const auto* param=c->templ->head->parameters[0]->name;
        if(c->owner!=slot_.address->owner||!c->owner->parent||c->member_count||!c->empty)return false;
        const Expr* conditions[5]{};
        for(unsigned j=0;j<5;++j) {
            const auto* a=expected_assert(w,j);
            if(!a||a->condition_checked||a->condition->facts)return false;
            conditions[j]=a->condition;
        }
        if(conditions[0]->kind!=ExprKind::Unary)return false;
        const auto& negate=static_cast<const UnaryExpr&>(*conditions[0]);
        const auto* ref=expected_id(negate.operand);
        const auto* predicate=expected_predicate(ref,c->owner->parent,1,param);
        const auto it=reference_or_patterns_.find(predicate);
        if(negate.op!=TokenKind::OP_LNOT||it==reference_or_patterns_.end()||
           ref->last().identifier!=trivial_copy_value_member(it->second.bool_primary)||
           graph_.names.find(c->owner,ref->components[0].identifier)||
           !expected_size_pattern(conditions[1],param,false)||!expected_size_pattern(conditions[2],param,true))return false;
        const auto* move=expected_noexcept(conditions[3]);const auto* destroy=expected_noexcept(conditions[4]);
        if(!move||!destroy||move->operand->kind!=ExprKind::FunctionalCast)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*move->operand);
        if(cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name||!expected_param_name(cast.type[0].name,param)||
           cast.braced||cast.aggregate||cast.arguments.size!=1)return false;
        const auto* fn=slot_reference(cast.arguments[0],param,true);
        const auto* base=slot_destructor(destroy->operand,param,false);
        if(!fn||!base||slot_reference(base,param,false)!=fn)return false;
        const auto* v=expected_valid_member(w,c);
        if(!v||v->constructor||v->alignment_request||graph_.symbol_attributes(v)||graph_.asm_label(v))return false;
        slot_.valid=v;slot_.guard=c;
        return true;
    }
    bool slot_assertion(const Decl* d,const Identifier* param,bool qualified) {
        if(!d||d->kind!=DeclKind::StaticAssert)return false;
        const auto& a=static_cast<const StaticAssertDecl&>(*d);
        if(!a.condition||a.condition->facts||a.independent_condition||a.condition_checked||a.user_defined_message)
            return false;
        const auto* n=expected_id(a.condition);
        if(!n||n->global||n->typename_keyword||n->components.size!=(qualified?3u:2u))return false;
        if(qualified&&(n->components[0].kind!=NameComponentKind::Identifier||n->components[0].has_arguments||
           !slot_.guard->owner->entity||n->components[0].identifier!=slot_.guard->owner->entity->name))return false;
        const auto& g=n->components[qualified?1:0];
        return g.kind==NameComponentKind::Identifier&&g.identifier==slot_.guard->name&&g.has_arguments&&
            g.arguments.size==1&&selector_written_type_arg(g.arguments[0],param)&&
            n->last().kind==NameComponentKind::Identifier&&!n->last().has_arguments&&
            n->last().identifier==slot_.valid->name;
    }
    static const Decl* slot_declaration(const Stmt* s) {
        return s&&s->kind==StmtKind::Declaration?static_cast<const DeclarationStmt*>(s)->declaration:nullptr;
    }
    bool slot_construction(const FunctionEntity* make,const FunctionEntity* drop) {
        if(!make||!drop||make->is_static||!drop->is_static||!make->templated||!drop->templated||
           make->type->param_count!=1||drop->type->param_count!=1||!IsVoid(drop->type->element))return false;
        const auto* mh=HeadOf(make);const auto* dh=HeadOf(drop);
        const auto* result=make->type->element;const auto* ptr=drop->type->params[0];
        if(mh->count!=2||mh->trailing_pack!=1||dh->count!=1||dh->trailing_pack!=1||
           !result||result->kind!=TypeKind::Pointer||!same_type(result->element,mh->parameters[0]->type)||
           !ptr||ptr->kind!=TypeKind::Pointer||!same_type(ptr->element,dh->parameters[0]->type))return false;
        const auto& body=make->body->body->items;
        slot_.construct_parameter=mh->parameters[0]->type;
        const auto* value=mh->parameters[0]->name;
        if(body.size!=3||!slot_assertion(slot_declaration(body[0]),value,false))return false;
        const auto* requirement=slot_declaration(body[1]);
        if(!requirement||requirement->kind!=DeclKind::StaticAssert)return false;
        const auto& a=static_cast<const StaticAssertDecl&>(*requirement);
        const auto* no=expected_noexcept(a.condition);
        if(a.independent_condition||a.condition_checked||a.user_defined_message||!no||
           no->operand->kind!=ExprKind::FunctionalCast)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*no->operand);
        if(cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name||!expected_param_name(cast.type[0].name,value)||
           cast.braced||cast.aggregate||cast.arguments.size!=1||!cast.arguments[0]||
           cast.arguments[0]->kind!=ExprKind::PackExpansion||
           !slot_reference(static_cast<const PackExpansionExpr*>(cast.arguments[0])->pattern,mh->parameters[1]->name,true))
            return false;
        const auto* ret=inert_return(body[2]);
        if(!ret||ret->kind!=ExprKind::New||ret->facts)return false;
        const auto& build=static_cast<const NewExpr&>(*ret);
        if(!build.global||!build.has_placement||build.placement.size!=1||build.parenthesized_type||
           build.constructor||build.deallocation||build.count||build.implicit_alignment||
           !expected_param_name(transform_name(build.type),value)||!build.initializer||
           build.initializer->kind!=InitializerKind::Parenthesized||build.initializer->arguments.size!=1||
           !slot_forward_pack(build.initializer->arguments[0],make)||
           !build.placement[0]||build.placement[0]->kind!=ExprKind::FunctionalCast)return false;
        const auto& token=static_cast<const FunctionalCastExpr&>(*build.placement[0]);
        if(token.type.size!=1||token.type[0].kind!=DeclSpecKind::Name||
           !expected_param_name(token.type[0].name,slot_.address->name)||!token.braced||token.aggregate||
           token.braced->elements.size!=1||!token.braced->elements[0]||
           token.braced->elements[0]->kind!=ExprKind::Cast)return false;
        const auto& address=static_cast<const CastExpr&>(*token.braced->elements[0]);
        if(address.cast!=TokenKind::KW_STATIC_CAST||!address.type||address.type->specifiers.size!=1||
           !search_word(address.type->specifiers[0],TokenKind::KW_VOID)||
           !cast_reference_declarator(address.type->declarator,TokenKind::OP_STAR,true,false)||
           !expected_param_name(expected_id(address.operand),slot_.bytes->name))return false;
        const auto& destroy=drop->body->body->items;
        if(destroy.size!=1||!drop->scope->bindings||!drop->scope->bindings->name)return false;
        const auto* arg=slot_destructor(slot_expression(destroy[0]),dh->parameters[0]->name,true);
        return arg&&expected_param_name(expected_id(arg),drop->scope->bindings->name);
    }
    static bool slot_public(const Decl* d) {
        return d&&d->kind==DeclKind::Access&&static_cast<const AccessDecl*>(d)->access==TokenKind::KW_PUBLIC;
    }
    bool slot_class(const ClassDecl& d,const Scope* home) {
        if(!tag_mode(home)||d.specifier.kind!=DeclSpecKind::Class||!analyzer_.native_function_uses())return false;
        const auto* w=d.specifier.class_specifier;
        if(!w||w->final||w->pack||w->attributes||w->storage||w->has_base_clause||!w->bases.empty()||
           !plain_name(w->name)||w->name->qualified())return false;
        const bool address=w->key==TokenKind::KW_STRUCT&&w->members.size==1&&!slot_.address;
        if(!address&&(w->key!=TokenKind::KW_CLASS||w->members.size!=9||!slot_.guard||slot_.store||
                     home!=slot_.address->owner||!slot_public(w->members[1])))return false;
        const auto* e=graph_.names.find(home,w->name->last().identifier);
        const auto* b=e&&e->tag==e->type&&!e->value?e->tag:nullptr;
        if(!b||b->kind!=BindingKind::Type||!b->entity||b->entity->kind!=EntityKind::Class||
           b->hidden||b->invisible||b->introduced_by_using||b->declared_in!=home||!binding_identity(b))return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        if(c->owner!=home||c->name!=b->name||c->key!=w->key||c->templ||!c->complete||c->empty||c->anonymous||
           !c->scope||c->scope->entity!=c||c->scope->parent!=home||c->scope->kind!=ScopeKind::Class||
           c->scope->directives||c->pack||c->packed||c->may_alias||c->alignment_request||c->bases||c->base_count||
           c->inherits_constructors||c->has_conversion_functions||c->dynamic||c->polymorphic||c->members_initialized||
           c->contains_volatile_or_union||c->member_count!=1||!c->members||c->members!=c->last_member||
           c->members->next||c->members->ordinal||!c->destructor||!c->destructor->implicit||!c->destructor->trivial||
           !checked_type(c->type)||c->type->target!=target_model::Target::Linux)return false;
        const auto* v=slot_field(c,w->members[0],c->members,address?Access::Public:Access::Private,!address);
        if(!v)return false;
        uint64_t size=0,align=0;
        if(address) {
            if(!new_pointer(v->type)||c->user_declared_constructor||!NativeStrictTemplateAudit::trivial_record(analyzer_,c->type)||
               !analyzer_.object_layout(c->type,size,align)||size!=8||align!=8||c->members->offset)return false;
            slot_.pointer=v;slot_.address=c;
        }else {
            const auto* t=v->type;
            if(t->kind!=TypeKind::Array||t->runtime_array()||t->c_variably_modified||t->bound!=64||
               !checked_type(t->element)||!byte_type(t->element)||t->element->cv||
               !analyzer_.object_layout(c->type,size,align)||size!=64||align!=16||c->members->offset||
               !slot_immobile(c,w,2,nullptr))return false;
            slot_.bytes=v;
            const auto* make=slot_method(c,w->members[7]);
            const auto* drop=slot_method(c,w->members[8]);
            if(!slot_construction(make,drop))return false;
            slot_.make=make;slot_.drop=drop;slot_.store=c;
        }
        return true;
    }
    // A dependent byte/T union has no layout or live member at declaration
    // time. Its optional special members are definitions only. Reject all
    // template-id selections, even if the resulting class is never used.
    const FunctionEntity* dormant_union_method(const ClassEntity* c,const Decl* item,bool ctor) {
        if(!item||item->kind!=DeclKind::SpecialMember)return nullptr;
        const auto& m=static_cast<const SpecialMemberDecl&>(*item);
        const auto* d=m.declarator;
        if(!m.specifiers.empty()||!d||d->name!=m.name||!m.name||m.name->global||
           m.name->components.size!=1||m.name->last().template_keyword||m.name->last().has_arguments||
           m.name->last().kind!=(ctor?NameComponentKind::Identifier:NameComponentKind::Destructor)||
           (!ctor&&m.name->last().destructor_decltype)||m.name->last().identifier!=c->name||
           d->attributes||d->abstract||d->nested||
           d->pack!=PackPosition::None||!d->pointers.empty()||d->suffixes.size!=1)return nullptr;
        const auto& fn=d->suffixes[0];
        if(fn.kind!=DeclaratorSuffixKind::Function||!fn.parameters||!fn.parameters->parameters.empty()||
           fn.parameters->ellipsis||fn.parameters->has_defaults||fn.qualifiers.size!=1||
           fn.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||fn.qualifiers[0].noexcept_operand)return nullptr;
        const auto* f=unused_storage_method(c,item,false);
        if(!f||f->constructor!=ctor||f->destructor==ctor||f->is_static||f->is_operator||
           f->type->param_count||!f->body->body->items.empty()||f->scope->parent!=c->scope||
           f->is_constexpr||f->is_explicit||!f->has_implicit_object()||!f->exception_spec||
           f->init_count||f->inits||graph_.throw_specification(f))return nullptr;
        return f;
    }
    bool dormant_storage_union(const TemplateDecl& t,const Scope* home,const ClassSpecifier* w) {
        if((w->members.size!=2&&w->members.size!=4)||TemplateConstraint(t))return false;
        const auto* c=inert_record_primary(t,home,w,1,false,TokenKind::KW_UNION);
        if(!c||c->empty||c->member_count!=2||!c->members||c->members->ordinal||
           !c->last_member||c->members->next!=c->last_member||c->last_member->next||
           c->last_member->ordinal!=1||!step(t.location))return false;
        const auto* tag=slot_field(c,w->members[0],c->members,Access::Public);
        const auto* payload=slot_field(c,w->members[1],c->last_member,Access::Public);
        const auto* p=c->templ->head->parameters[0];
        if(!tag||!payload||tag==payload||tag->type->kind!=TypeKind::Fundamental||
           tag->type->fundamental!=FundamentalType::UnsignedChar||!same_type(payload->type,p->type))return false;
        for(unsigned i=0;i<2;++i) {
            const auto& field=static_cast<const SimpleDecl&>(*w->members[i]);
            const auto* dec=field.declarators[0].declarator;
            if(!step(field.location)||dec->abstract||dec->nested||!dec->pointers.empty()||
               !dec->suffixes.empty()||dec->pack!=PackPosition::None)return false;
            const auto& specs=field.specifiers;
            if(i==0) {
                if(specs.size!=2||specs[0].kind!=DeclSpecKind::Keyword||specs[1].kind!=DeclSpecKind::Keyword||
                   specs[0].keyword!=TokenKind::KW_UNSIGNED||specs[1].keyword!=TokenKind::KW_CHAR)return false;
            }else if(specs.size!=1||specs[0].kind!=DeclSpecKind::Name||
                     !expected_param_name(specs[0].name,p->name))return false;
        }
        const bool methods=w->members.size==4;
        if(c->user_declared_constructor!=methods||c->not_aggregate!=methods)return false;
        if(methods) {
            const auto* ctor=dormant_union_method(c,w->members[2],true);
            const auto* dtor=dormant_union_method(c,w->members[3],false);
            // A dependent class may not have a concrete destructor slot yet.
            // Check the bound body above without synthesizing any member.
            if(!ctor||!dtor||(c->destructor&&dtor!=c->destructor)||ctor==dtor)return false;
            const auto* init=ctor->body->ctor_initializer;
            if(!init||init->initializers.size!=1)return false;
            const auto& m=init->initializers[0];
            if(!expected_param_name(m.name,tag->name)||m.braced||m.pack||m.list||m.arguments.size!=1||
               !m.arguments[0]||m.arguments[0]->kind!=ExprKind::Literal||
               !expected_literal(m.arguments[0],"0")||!step(m.location))return false;
        }
        if(!inert_class_templates_.insert(c).second)return false;
        out_.lookup_identity_checks+=methods?5:3;
        return true;
    }
    bool slot_template(const TemplateDecl& td,const Scope* home) {
        if(!td.declaration||td.declaration->kind!=DeclKind::Class||!tag_mode(home))return false;
        const auto& d=static_cast<const ClassDecl&>(*td.declaration);
        const auto* w=d.specifier.kind==DeclSpecKind::Class?d.specifier.class_specifier:nullptr;
        if(!w)return false;
        if(w->key==TokenKind::KW_UNION)return dormant_storage_union(td,home,w);
        if(!slot_.place||!slot_.release||slot_.owner)return false;
        if(!slot_.guard&&home==slot_.address->owner&&w->members.size==6) {
            const auto* c=inert_record_primary(td,home,w,1);
            return c&&slot_guard(w,c);
        }
        if(!slot_.store||home!=slot_.store->owner->parent||w->members.size!=16||!slot_public(w->members[3]))
            return false;
        const auto* c=inert_record_primary(td,home,w,1,false,TokenKind::KW_CLASS);
        if(!c||c->member_count!=2||!c->members||c->members->ordinal||c->members->next!=c->last_member||
           !c->last_member||c->last_member->next||c->last_member->ordinal!=1)return false;
        const auto* param=c->templ->head->parameters[0];
        const auto* storage=slot_field(c,w->members[1],c->members,Access::Private);
        const auto* active=slot_field(c,w->members[2],c->last_member,Access::Private);
        if(!slot_assertion(w->members[0],param->name,true)||!storage||!same_type(storage->type,slot_.store->type)||
           !active||active->type->kind!=TypeKind::Pointer||!same_type(active->type->element,param->type)||
           !slot_immobile(c,w,4,active->name))return false;
        // The class template is never a runtime class. Do not inspect or
        // evaluate dependent operations as if they were checked T bodies.
        const FunctionEntity* methods[7]{};
        for(unsigned i=9;i<16;++i) {
            const auto* f=methods[i-9]=slot_method(c,w->members[i]);
            if(!f||f->is_static||f->constructor||f->is_operator||f->destructor!=(i==9)||
               f->templated!=(i==13)||f->type->param_count!=unsigned(i==13||i==15))return false;
        }
        slot_.owner_parameter=param->name;
        if(!slot_owner_methods(methods,storage,active,param->type)||!inert_class_templates_.insert(c).second)return false;
        slot_.owner=c;
        return true;
    }
    bool slot_forward_pack(const Expr* e,const FunctionEntity* make,const Binding* arg=nullptr) {
        const auto* rt=slot_.address->owner->parent;
        if(!e||e->kind!=ExprKind::PackExpansion||e->facts||!rt||!rt->entity||!rt->parent||!rt->parent->entity)
            return false;
        const auto* p=static_cast<const PackExpansionExpr*>(e)->pattern;
        if(!p||p->kind!=ExprKind::Call||p->facts)return false;
        const auto& call=static_cast<const CallExpr&>(*p);
        if(!arg)arg=make->scope->bindings;
        const auto* n=expected_id(call.callee);
        if(!arg||!arg->name||arg->next||call.arguments.size!=1||
           !expected_param_name(expected_id(call.arguments[0]),arg->name)||
           !n||n->global||n->dependent_qualifier||n->components.size!=3)return false;
        for(unsigned i=0;i<2;++i) {
            const auto& x=n->components[i];
            if(x.kind!=NameComponentKind::Identifier||x.template_keyword||x.has_arguments||
               x.identifier!=(i?rt:rt->parent)->entity->name)return false;
        }
        const auto& id=n->last();
        const auto* h=HeadOf(make);
        if(!h||!h->count||h->trailing_pack+1!=h->count||id.kind!=NameComponentKind::Identifier||
           id.template_keyword||!id.has_arguments||id.arguments.size!=1||
           !selector_written_type_arg(id.arguments[0],h->parameters[h->trailing_pack]->name))return false;
        const auto* entry=graph_.names.find(rt,id.identifier);
        unsigned matches=0;
        for(const auto* it=entry?entry->functions:nullptr;it;it=it->next) {
            if(!step(e->location))return false;
            const auto f=inert_functions_.find(function(it->binding));
            if(f==inert_functions_.end()||f->second.role!=InertRole::Forward)return false;
            ++matches;
        }
        return matches==2;
    }
    static const Expr* slot_unary(const Expr* e,TokenKind op) {
        return e&&e->kind==ExprKind::Unary&&static_cast<const UnaryExpr*>(e)->op==op?
            static_cast<const UnaryExpr*>(e)->operand:nullptr;
    }
    bool slot_transfer(const FunctionEntity* f,const Expr* guard,const Expr* init,
                       const Identifier* source,const Identifier* active) {
        const auto* arg=f->type->params?f->type->params[0]:nullptr;
        if(!arg||arg->kind!=TypeKind::LValueReference||!arg->element||arg->element->cv||
           !f->owner||ClassOf(arg->element)!=f->owner->entity||!init||init->kind!=ExprKind::Call)return false;
        const auto field=[&](const Expr* e) {
            if(!e||e->kind!=ExprKind::Member)return false;
            const auto& m=static_cast<const MemberExpr&>(*e);
            return m.op==TokenKind::OP_DOT&&expected_param_name(expected_id(m.base),source)&&
                expected_param_name(m.member,active);
        };
        const auto* all=expected_binary(guard,TokenKind::OP_LOR);
        const auto* either=all?expected_binary(all->left,TokenKind::OP_LOR):nullptr;
        const auto* self=either?expected_binary(either->left,TokenKind::OP_EQ):nullptr;
        if(!self||!self->left||self->left->kind!=ExprKind::KeywordLiteral||
           static_cast<const KeywordLiteralExpr*>(self->left)->keyword!=TokenKind::KW_THIS||
           !expected_param_name(expected_id(slot_unary(self->right,TokenKind::OP_AMP)),source)||
           !expected_param_name(expected_id(either->right),active)||
           !field(slot_unary(all->right,TokenKind::OP_LNOT)))return false;
        const auto& mv=static_cast<const CallExpr&>(*init);
        const auto* n=expected_id(mv.callee);
        const auto* rt=slot_.store->owner->parent;
        if(!plain_name(n)||n->global||n->components.size!=3||!rt||!rt->entity||!rt->parent||!rt->parent->entity||
           n->components[0].identifier!=rt->parent->entity->name||n->components[1].identifier!=rt->entity->name||
           mv.arguments.size!=1||!field(slot_unary(mv.arguments[0],TokenKind::OP_STAR)))return false;
        const auto* entry=graph_.names.find(rt,n->last().identifier);
        if(!entry||!entry->functions||entry->functions->next)return false;
        const auto method=inert_functions_.find(function(entry->functions->binding));
        return method!=inert_functions_.end()&&method->second.role==InertRole::RemoveReference;
    }
    static bool slot_object_call(const Expr* e,const Identifier* name) {
        if(!e||e->kind!=ExprKind::Call||e->facts)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        return call.arguments.empty()&&expected_param_name(expected_id(call.callee),name);
    }
    // Check only the dependency-free member identities and the state
    // transition syntax. No lifetime claim follows for a substituted T.
    bool slot_owner_methods(const FunctionEntity* const* role,const VariableEntity* storage,
                            const VariableEntity* active,const Type* element) {
        const auto* dt=role[0];const auto* occupied=role[1];
        const auto* get=role[2];const auto* read=role[3];
        const auto* emplace=role[4];const auto* reset=role[5];const auto* move=role[6];
        const auto* name=active->name;
        if(dt->body->body->items.size!=1||!IsVoid(reset->type->element)||
           !slot_object_call(slot_expression(dt->body->body->items[0]),reset->name)||
           !pair_bool(occupied->type->element)||!pair_bool(emplace->type->element)||!pair_bool(move->type->element)||
           occupied->body->body->items.size!=1||occupied->type->function_cv!=kConst||
           get->name!=read->name||get->type->function_cv||read->type->function_cv!=kConst||
           !same_type(get->type->element,active->type))return false;
        const auto* test=expected_binary(inert_return(occupied->body->body->items[0]),TokenKind::OP_NE);
        if(!test||!expected_param_name(expected_id(test->left),name)||!slot_nullptr(test->right))return false;
        for(const auto* fn:{get,read}) {
            const auto* result=fn->type->element;
            if(!result||result->kind!=TypeKind::Pointer||!result->element||
               result->element->cv!=(fn==get?0:kConst)||!same_type(result->element->unqualified,element)||
               fn->body->body->items.size!=1||
               !expected_param_name(expected_id(inert_return(fn->body->body->items[0])),name))return false;
        }
        const auto& clear=reset->body->body->items;
        const auto* yes=clear.size==1?search_if(clear[0]):nullptr;
        const auto* block=yes?search_block(yes->then_branch,3):nullptr;
        if(!block||yes->else_branch||!expected_param_name(expected_id(yes->condition.expression),name))return false;
        const auto* obj=slot_local(block->items[0]);
        const auto* set=expected_binary(slot_expression(block->items[1]),TokenKind::OP_ASS,ExprKind::Assign);
        const auto* last=slot_expression(block->items[2]);
        if(!obj||!expected_param_name(expected_id(obj->initializer->expression),name)||
           !set||!expected_param_name(expected_id(set->left),name)||!slot_nullptr(set->right)||
           !last||last->kind!=ExprKind::Call)return false;
        const auto& drop=static_cast<const CallExpr&>(*last);
        const auto* t=expected_id(drop.callee);
        if(!plain_name(t)||t->global||t->components.size!=3||!slot_.store->owner->entity||
           t->components[0].identifier!=slot_.store->owner->entity->name||
           t->components[1].identifier!=slot_.store->name||t->last().identifier!=slot_.drop->name||
           drop.arguments.size!=1||!expected_param_name(expected_id(drop.arguments[0]),obj->declarator->name->last().identifier))
            return false;
        for(const auto* fn:{emplace,move}) {
            const bool transfer=fn==move;
            const auto& items=fn->body->body->items;
            if(items.size!=(transfer?5u:4u))return false;
            const auto* stop=search_if(items[0]);
            const auto* local=slot_local(items[1]);
            const auto* assign=expected_binary(slot_expression(items[2]),TokenKind::OP_ASS,ExprKind::Assign);
            if(!stop||stop->else_branch||!inert_bool_literal(inert_return(stop->then_branch),false)||
               !local||!assign||!expected_param_name(expected_id(assign->left),name)||
               !expected_param_name(expected_id(assign->right),local->declarator->name->last().identifier)||
               !expected_true(inert_return(items[items.size-1])))return false;
            const auto* rhs=local->initializer->expression;
            if(rhs->kind!=ExprKind::Call)return false;
            const auto& call=static_cast<const CallExpr&>(*rhs);
            if(!call.callee||call.callee->kind!=ExprKind::Member||call.arguments.size!=1)return false;
            const auto& member=static_cast<const MemberExpr&>(*call.callee);
            const auto* dest=member.member;
            if(member.op!=TokenKind::OP_DOT||!expected_param_name(expected_id(member.base),storage->name)||
               !dest||dest->global||dest->components.size!=1||dest->last().kind!=NameComponentKind::Identifier||
               dest->last().identifier!=slot_.make->name||dest->last().arguments.size!=1||
               !selector_written_type_arg(dest->last().arguments[0],slot_.owner_parameter))return false;
            if(!transfer) {
                if(!expected_param_name(expected_id(stop->condition.expression),name)||
                   !slot_forward_pack(call.arguments[0],fn))return false;
            }else {
                const auto* tail=slot_expression(items[3]);
                const auto* source=fn->scope->bindings;
                if(!source||!source->name||!tail||tail->kind!=ExprKind::Call||
                   !slot_transfer(fn,stop->condition.expression,call.arguments[0],source->name,name))return false;
                const auto& erase=static_cast<const CallExpr&>(*tail);
                if(!erase.arguments.empty()||!erase.callee||erase.callee->kind!=ExprKind::Member)return false;
                const auto& m=static_cast<const MemberExpr&>(*erase.callee);
                if(m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,reset->name)||
                   !expected_param_name(expected_id(m.base),source->name))return false;
            }
        }
        return true;
    }
    static bool slot_nullptr(const Expr* e) {
        return e&&!e->facts&&e->kind==ExprKind::KeywordLiteral&&
            static_cast<const KeywordLiteralExpr*>(e)->keyword==TokenKind::KW_NULLPTR;
    }
    const InitDeclarator* slot_local(const Stmt* s) {
        const auto* d=slot_declaration(s);
        if(!d||d->kind!=DeclKind::Simple)return nullptr;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(decl.attributes||decl.decomposition||decl.declarators.size!=1||decl.specifiers.size!=1||
           decl.specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(decl.specifiers[0].name,slot_.owner_parameter))
            return nullptr;
        const auto& x=decl.declarators[0];
        return x.initializer&&x.initializer->kind==InitializerKind::Assign&&x.initializer->expression&&
            cast_reference_declarator(x.declarator,TokenKind::OP_STAR,false,false)?&x:nullptr;
    }
    bool slot_related(const FunctionEntity* f) const {
        if(!f)return false;
        if(callback_related(f))return true;
        if(slot_.methods.contains(f)||(f->primary&&slot_.methods.contains(f->primary)))return true;
        const auto* scope=f->owner;
        if(!scope||scope->kind!=ScopeKind::Class||!scope->entity||scope->entity->kind!=EntityKind::Class)
            return false;
        const auto* c=static_cast<const ClassEntity*>(scope->entity);
        return c==slot_.address||c==slot_.store||c==slot_.guard||c==slot_.owner||
            (c->templ&&c->templ->pattern&&
             (c->templ->pattern==slot_.guard||c->templ->pattern==slot_.owner));
    }
    // One dependent guard id in construct<T,Args...>, another in the
    // owner<T> primary. Both must map to the same canonical dependent key.
    // Reject any extra repeat, even from unevaluated syntax. In particular,
    // never intern a concrete guard in order to answer this question.
    bool slot_specialization(const SpecializationKey& key,const Entity* result) {
        if(callback_.primary) {
            if(!callback_instance(key,result))return true;
            if(callback_.slot&&result==callback_.slot)return false;
        }
        if(slot_.guard&&key.primary==slot_.guard) {
            if(slot_.dependent_formation||!slot_.owner||!result||result->kind!=EntityKind::Class||
               key.count!=1||!key.arguments||!key.arguments[0]||
               key.arguments[0]->kind!=TypeKind::TemplateParameter||
               !same_type(key.arguments[0],slot_.construct_parameter)||
               !same_type(key.arguments[0],slot_.owner->templ->head->parameters[0]->type))return true;
            const auto* c=static_cast<const ClassEntity*>(result);
            const auto* f=c->templ;
            if(!f||f->pattern!=slot_.guard||!f->dependent||f->role!=TemplateRole::Specialization||
               f->arguments!=key.arguments||f->argument_count!=1||f->dependent_repeats!=1||
               f->definition||f->definition_parameters||f->definition_state!=FactState::NotStarted||
               f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||f->partial||
               f->alias_stand_in||c->complete||c->scope||c->members||c->layout!=FactState::NotStarted)return true;
            slot_.dependent_formation=true;
        }
        return slot_.address&&((key.primary&&key.primary->kind==EntityKind::Function&&
            slot_related(static_cast<const FunctionEntity*>(key.primary)))||
            (result&&result->kind==EntityKind::Function&&slot_related(static_cast<const FunctionEntity*>(result))));
    }
    bool complete_slot() {
        if(!callback_finish())return false;
        if(!slot_.address)return true;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||!slot_.dependent_formation||!slot_.place||!slot_.release||!slot_.guard||!slot_.store||!slot_.owner||
           slot_.methods.size()!=19||!inert_new_functions_.contains(slot_.place)||
           !inert_new_functions_.contains(slot_.release))return false;
        for(const auto& u:*uses)
            if(!step(UINT32_MAX)||slot_related(u.target)||slot_related(u.caller))return false;
        for(const auto* f:analyzer_.explicit_instantiations())
            if(!step(UINT32_MAX)||slot_related(f))return false;
        for(const auto* v:analyzer_.demanded_variables())
            if(!step(UINT32_MAX)||v==slot_.valid||v==slot_.pointer||v==slot_.bytes)return false;
        out_.lookup_identity_checks+=slot_.methods.size()+4;
        return true;
    }

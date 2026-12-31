// SPDX-License-Identifier: Apache-2.0
// A closed family of raw-pointer allocator declarations. Dependent bodies
// have no lifetime proof: none may be specialized, evaluated or emitted.
// Only an unobserved trivial default construction has a separate rule.
    struct DormantAllocator {
        enum Stage { Limit, Build, At, Destroy, Primary, Equal, Unequal, Forward, Traits, Done };
        Stage next=Limit;
        const Scope *detail=nullptr,*api=nullptr;
        const FunctionEntity *limit=nullptr,*build=nullptr,*allocate=nullptr,*release=nullptr;
        const ClassEntity *type=nullptr,*traits=nullptr,*partial=nullptr,*rebind=nullptr;
        const ClassEntity* length_error=nullptr;
        const ClassEntity* concrete=nullptr;
        const FunctionEntity *initialized=nullptr,*create=nullptr,*convert=nullptr;
        const FunctionEntity *caller=nullptr,*concrete_default=nullptr;
        bool concrete_seen=false;
        const Identifier* value_type=nullptr;
        unsigned local_count=0;
        unsigned requests=0;
        bool projected=false;
        const Binding* alias=nullptr;
        std::unordered_set<const FunctionEntity*> functions;
        std::unordered_map<const ClassEntity*,unsigned> forms;
    } alloc_;
    const Scope* allocator_rt() const {return slot_.address->owner->parent;}
    static const Type* alloc_pointee(const Type* type,bool ref=false,bool cv=false) {
        const auto kind=ref?TypeKind::LValueReference:TypeKind::Pointer;
        return type&&type->kind==kind&&!type->cv&&type->element&&type->element->cv==(cv?kConst:0)?
            type->element->unqualified:nullptr;
    }
    static const Expr* alloc_condition(const Decl* d) {
        if(!d||d->kind!=DeclKind::StaticAssert)return nullptr;
        const auto& a=static_cast<const StaticAssertDecl&>(*d);
        return a.condition&&!a.condition->facts&&!a.condition_checked&&!a.independent_condition&&
            !a.user_defined_message?a.condition:nullptr;
    }
    bool alloc_guard(const Decl* d,const Scope* from,const Identifier* p,bool qualified,unsigned guard,uint32_t point) {
        const auto* e=alloc_condition(d);
        if(guard) {
            if(!e||e->kind!=ExprKind::Unary||static_cast<const UnaryExpr*>(e)->op!=TokenKind::OP_LNOT)return false;
            e=static_cast<const UnaryExpr*>(e)->operand;
        }
        const auto* n=expected_id(e);
        const auto* rt=allocator_rt();
        if(!n||n->global||!n->dependent_qualifier||n->typename_keyword||n->components.size!=(qualified?4u:2u)||
           (qualified&&(!point||!element_namespace(from,n,rt,2,2,point)))||n->last().kind!=NameComponentKind::Identifier||
           n->last().template_keyword||n->last().has_arguments)return false;
        const auto& x=n->components[qualified?2:0];
        if(!invoke_component(x,guard==1?1:2)||!selector_written_type_arg(x.arguments[0],p)||
           (!qualified&&!element_lookup(from,rt,x.identifier,n->location)))return false;
        const auto* entry=graph_.names.find(rt,x.identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!IsClassTemplate(tag)||tag->declared_in!=rt||tag->introduced_by_using)return false;
        const auto* pred=static_cast<const ClassEntity*>(tag->entity);
        if(guard==1) {
            const auto it=reference_or_patterns_.find(pred);
            return it!=reference_or_patterns_.end()&&n->last().identifier==trivial_copy_value_member(it->second.bool_primary);
        }
        const auto* base=same_type_base(pred,false);
        if(!base||!same_type_patterns_.contains(pred)||!same_type_patterns_.at(pred).partial||
           n->last().identifier!=trivial_copy_value_member(base->templ->pattern))return false;
        const auto& a=x.arguments[1];
        if(a.pack)return false;
        if(guard==2)return !a.expression&&selector_void_default(a.type);
        const auto* cv=a.type?transform_name(a.type):expected_id(a.expression);
        if(!cv||cv->global||cv->components.size!=(qualified?3u:1u)||!invoke_component(cv->last(),1)||
           !selector_written_type_arg(cv->last().arguments[0],p)||
           (qualified?!element_namespace(from,cv,rt,2,1,point):!element_lookup(from,rt,cv->last().identifier,cv->location)))return false;
        const auto* q=graph_.names.find(rt,cv->last().identifier);
        const auto found=transform_forward_aliases_.find(q?q->type:nullptr);
        if(found==transform_forward_aliases_.end())return false;
        const auto comp=cv_compositions_.find(found->second);
        return comp!=cv_compositions_.end()&&!comp->second.ref_first;
    }
    bool alloc_head(const TemplateDecl& d,const TemplateHead* h,const Scope* scope,const Scope* owner,
                    unsigned n,bool variadic) {
        if(!h||!scope||scope->parent!=owner||scope->kind!=ScopeKind::TemplateParameters||scope->directives||
           !d.parameters||d.parameters->parameters.size!=n||!n||n>2||h->count!=n||!h->parameters||
           h->trailing_pack!=n-unsigned(variadic)||h->argument_defaults||TemplateConstraint(d)||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h))return false;
        for(unsigned i=0;i<n;++i) {
            const auto* p=h->parameters[i];const auto* a=d.parameters->parameters[i];
            if(!a||!p||!p->name||p->owner!=scope||a->name!=p->name||p->index!=i||!p->canonical||
               a->kind!=TemplateParameterKind::Type||a->pack!=p->pack||a->pack!=(i>=h->trailing_pack)||
               a->default_type||a->default_value||p->non_type||p->template_template||!checked_type(p->type)||
               p->type->kind!=TypeKind::TemplateParameter||(h->defaults&&h->defaults[i])||
               (h->default_values&&h->default_values[i]))return false;
            if(!p->pack&&!selector_type_head(a,p,scope,i,false,nullptr,nullptr))return false;
        }
        return true;
    }
    // Every body must have matching declaration, template head, parameters
    // and definition scope. No implicit instantiation is requested here.
    const FunctionEntity* alloc_function(const Decl* item,const Scope* owner,unsigned heads,unsigned params,
                                        bool ce,bool nt,bool pack=false,bool pending=false,bool discard=false) {
        if(!item||!step(item->location))return nullptr;
        const auto* t=item->kind==DeclKind::Template?static_cast<const TemplateDecl*>(item):nullptr;
        if(t)item=t->declaration;
        if(bool(t)!=bool(heads)||!item||item->kind!=DeclKind::Function)return nullptr;
        const auto& d=static_cast<const FunctionDecl&>(*item);
        const auto* b=d.declared;
        const auto* f=function(b);
        const bool member=owner->kind==ScopeKind::Class;
        if(bool(d.attributes)!=discard||(discard&&(d.attributes->kind!=AttributeKind::Nodiscard||d.attributes->next||
           d.attributes->gnu||d.attributes->pack))||!b||!f||!binding_identity(b)||b->entity!=f||
           b->kind!=BindingKind::Function||b->declared_in!=owner||b->introduced_by_using||b->hidden||b->invisible||
           (member&&b->access!=Access::Public)||f->owner!=owner||f->name!=b->name||!f->name||!f->defined||
           !f->scope||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||!f->body||
           !d.body.body||f->body->body!=d.body.body||d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||
           f->member!=member||f->templated!=bool(t)||f->defaulted||f->implicit||f->deleted||
           f->constructor||f->destructor||f->is_virtual||f->explicit_object||f->constraint_predicate||
           f->is_constexpr!=ce||f->is_consteval||f->nothrow!=nt||f->exception_spec!=(nt||pending)||
           f->noexcept_pending!=pending||f->instantiated||f->primary||f->explicit_instantiation||
           f->extern_instantiation||f->explicit_specialization||f->used||f->definition_demanded||
           f->odr_use_observations||f->demand_node||f->demands||f->last_demand||f->default_arguments||
           f->contracts||f->c_linkage||f->internal_linkage||!explicit_abi_supported(f)||
           graph_.symbol_attributes(f)||graph_.asm_label(f)||graph_.throw_specification(f)||
           !checked_type(f->type)||f->type->kind!=TypeKind::Function||f->type->variadic||f->type->param_count!=params||
           (params&&!f->type->params)||!checked_type(f->type->element)||!f->parameters||
           f->parameters->parameters.size!=params||f->parameters->has_defaults||f->parameters->ellipsis)return nullptr;
        if(t&&!alloc_head(*t,HeadOf(f),f->template_parameters,owner,heads,pack))return nullptr;
        if(f->scope->parent!=(t?f->template_parameters:owner))return nullptr;
        auto* arg=f->scope->bindings;
        for(unsigned i=0;i<params;++i,arg=arg->next) {
            if(!arg||arg->kind!=BindingKind::Parameter||!arg->entity||arg->entity->owner!=f->scope||
               arg->entity->kind!=EntityKind::Parameter||!same_type(arg->type,arg->entity->type)||!checked_type(f->type->params[i])||
               !same_type(arg->type,f->type->params[i])||
               (arg->name?!exchange_parameter(f->scope,arg,arg->name,arg->type):bool(arg->declared_in)))return nullptr;
        }
        if(arg)return nullptr;
        const auto* entry=graph_.names.find(owner,f->name);
        unsigned match=0;
        for(auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            if(!step(item->location))return nullptr;
            if(node->binding==b)++match;
        }
        return match==1?f:nullptr;
    }
    bool alloc_extent(const Expr* e,const Identifier* p) {
        if(!e||e->kind!=ExprKind::Sizeof||e->facts)return false;
        const auto& x=static_cast<const SizeofExpr&>(*e);
        return x.type?(!x.operand&&expected_param_name(transform_name(x.type),p)):
            x.parenthesized&&expected_param_name(expected_id(x.operand),p);
    }
    bool alloc_prefix(const FunctionEntity* f) {
        const auto& body=f->body->body->items;
        const auto* p=HeadOf(f)->parameters[0]->name;
        return body.size==3&&alloc_guard(slot_declaration(body[0]),f->scope,p,false,0,f->definition_ordinal)&&
            expected_size_pattern(alloc_condition(slot_declaration(body[1])),p,true);
    }
    bool alloc_limit(const TemplateDecl& t,const Scope* scope) {
        if(scope->parent!=allocator_rt())return false;
        const auto* f=alloc_function(&t,scope,1,0,true,true);
        if(!f||!wide_unsigned(f->type->element)||f->type->element->cv||!alloc_prefix(f))return false;
        const auto* p=HeadOf(f)->parameters[0]->name;
        const auto* b=expected_binary(inert_return(f->body->body->items[2]),TokenKind::OP_DIV);
        if(!b||!alloc_extent(b->right,p)||!b->left||b->left->kind!=ExprKind::Cast)return false;
        const auto& cast=static_cast<const CastExpr&>(*b->left);
        const auto* name=transform_name(cast.type);
        if(cast.cast!=TokenKind::KW_STATIC_CAST||!cast.operand||cast.operand->kind!=ExprKind::Unary||
           !name||!plain_name(name)||name->global||name->components.size!=2)return false;
        const auto& minus=static_cast<const UnaryExpr&>(*cast.operand);
        // A later anonymous namespace also nominates its members at
        // global scope. Only directives visible at this definition can
        // affect the qualifier of the non-dependent size type.
        const auto point=f->definition_ordinal;
        if(!point||point>graph_.bindings)return false;
        const auto* api=invoke_namespace(graph_.global,name->components[0],point);
        const auto* e=api?graph_.names.find(api,name->last().identifier):nullptr;
        const auto* a=e?e->type:nullptr;
        if(!a||a->kind!=BindingKind::TypeAlias||a->declared_in!=api||!a->ordinal||a->ordinal>point||
           !isolated_at(api,point)||!element_namespace(f->scope,name,api,1,1,point)||
           !same_type(a->type,f->type->element)||
           minus.op!=TokenKind::OP_MINUS||!expected_literal(minus.operand,"1"))return false;
        alloc_.limit=f;alloc_.detail=scope;alloc_.api=api;
        return true;
    }
    static const CallExpr* alloc_call(const Expr* e,unsigned count) {
        if(!e||e->kind!=ExprKind::Call||e->facts)return nullptr;
        const auto* c=static_cast<const CallExpr*>(e);
        return c->callee&&c->arguments.size==count?c:nullptr;
    }
    bool alloc_forwarding(const CallExpr* call,const FunctionEntity* f,const FunctionEntity* target,
                          const Binding* dest=nullptr) {
        const auto* n=call?expected_id(call->callee):nullptr;
        const auto* p=HeadOf(f)?HeadOf(f)->parameters[0]:static_cast<const ClassEntity*>(f->owner->entity)->templ->head->parameters[0];
        const auto point=f->definition_ordinal;
        if(!target||!n||!point||!target->definition_ordinal||target->definition_ordinal>=point||
           !element_namespace(f->scope,n,alloc_.detail,3,1,point)||
           !invoke_component(n->last(),1)||n->last().identifier!=target->name||
           !selector_written_type_arg(n->last().arguments[0],p->name))return false;
        return !dest||(dest->name&&dest->next&&expected_param_name(expected_id(call->arguments[0]),dest->name)&&
            slot_forward_pack(call->arguments[1],f,dest->next));
    }
    bool alloc_void_cast(const Expr* e,const Identifier* name) {
        if(!e||e->kind!=ExprKind::Cast)return false;
        const auto& x=static_cast<const CastExpr&>(*e);
        return x.cast==TokenKind::KW_STATIC_CAST&&x.type&&x.type->specifiers.size==1&&
            search_word(x.type->specifiers[0],TokenKind::KW_VOID)&&
            cast_reference_declarator(x.type->declarator,TokenKind::OP_STAR,true,false)&&
            expected_param_name(expected_id(x.operand),name);
    }
    bool alloc_pack(const FunctionEntity* f,unsigned offset) {
        const auto* h=HeadOf(f);
        const auto* pack=f->type->params[offset+1];
        return same_type(alloc_pointee(f->type->params[offset]),h->parameters[0]->type)&&
            pack->kind==TypeKind::Expansion&&pack->element&&pack->element->kind==TypeKind::RValueReference&&
            same_type(pack->element->element,h->parameters[1]->type);
    }
    bool alloc_build(const TemplateDecl& t,const Scope* scope,bool facade) {
        if(scope!=(facade?alloc_.api:alloc_.detail))return false;
        const auto* f=alloc_function(&t,scope,2,2,facade,false,true);
        if(!f||!alloc_pack(f,0)||!same_type(f->type->element,f->type->params[0]))return false;
        const auto* dest=f->scope->bindings;
        const auto& body=f->body->body->items;
        if(facade)return body.size==1&&alloc_forwarding(alloc_call(inert_return(body[0]),2),f,alloc_.build,dest);
        if(!dest->name||!alloc_prefix(f))return false;
        const auto* e=inert_return(body[2]);
        if(!e||e->kind!=ExprKind::New||e->facts)return false;
        const auto& build=static_cast<const NewExpr&>(*e);
        if(!build.global||!build.has_placement||build.placement.size!=1||build.parenthesized_type||
           build.constructor||build.deallocation||build.count||build.implicit_alignment||
           !expected_param_name(transform_name(build.type),HeadOf(f)->parameters[0]->name)||!build.initializer||
           build.initializer->kind!=InitializerKind::Parenthesized||build.initializer->arguments.size!=1||
           !slot_forward_pack(build.initializer->arguments[0],f,dest->next)||
           !build.placement[0]||build.placement[0]->kind!=ExprKind::FunctionalCast)return false;
        const auto& token=static_cast<const FunctionalCastExpr&>(*build.placement[0]);
        if(token.type.size!=1||token.type[0].kind!=DeclSpecKind::Name||!token.braced||token.aggregate||
           token.braced->elements.size!=1||!alloc_void_cast(token.braced->elements[0],dest->name))return false;
        const auto* n=token.type[0].name;
        if(!plain_name(n)||n->global||n->components.size!=2||n->last().identifier!=slot_.address->name||
           !element_lookup(f->scope,allocator_rt(),n->components[0].identifier,n->location)||
           invoke_namespace(allocator_rt(),n->components[0])!=slot_.address->owner)return false;
        alloc_.build=f;return true;
    }
    static bool alloc_builtin(const CallExpr* call,GnuBuiltin which) {
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!plain_name(n)||n->global||n->components.size!=1)return false;
        const auto* id=n->last().identifier;
        GnuBuiltinEntry entry{};
        return id&&FindGnuBuiltin(id->spelling,id->length,entry)&&entry.builtin==which;
    }
    bool alloc_destroy(const TemplateDecl& t,const Scope* scope) {
        const auto* f=scope==alloc_.api?alloc_function(&t,scope,1,1,true,false):nullptr;
        if(!f||!IsVoid(f->type->element))return false;
        const auto* p=HeadOf(f)->parameters[0];
        const auto* id=f->scope->bindings->name;
        const auto& items=f->body->body->items;
        if(!id||!same_type(alloc_pointee(f->type->params[0]),p->type)||items.size!=1||
           !items[0]||items[0]->kind!=StmtKind::If)return false;
        const auto& branch=static_cast<const IfStmt&>(*items[0]);
        const auto* test=branch.condition.expression;
        if(!branch.is_constexpr||branch.constexpr_value||branch.condition.declaration||
           !test||test->kind!=ExprKind::BuiltinTrait||!search_block(branch.then_branch,1)||
           !expected_param_name(expected_id(slot_destructor(slot_expression(branch.else_branch),p->name,true)),id))return false;
        const auto& trait=static_cast<const BuiltinTraitExpr&>(*test);
        const auto* r=static_cast<const CompoundStmt*>(branch.then_branch)->items[0];
        if(trait.trait!=GnuTrait::IsArray||trait.types.size!=1||!expected_param_name(transform_name(trait.types[0]),p->name)||
           !r||r->kind!=StmtKind::RangeFor)return false;
        const auto& loop=static_cast<const RangeForStmt&>(*r);
        const auto* d=loop.declarator;
        if(loop.facts||!d||!plain_name(d->name)||d->name->qualified()||d->pointers.size!=1||
           d->pointers[0].kind!=TokenKind::OP_AMP||!d->suffixes.empty()||d->nested||d->attributes||
           loop.specifiers.size!=1||!search_word(loop.specifiers[0],TokenKind::KW_AUTO)||
           !loop.range||loop.range->kind!=ExprKind::Unary)return false;
        const auto& star=static_cast<const UnaryExpr&>(*loop.range);
        const auto* call=alloc_call(slot_expression(loop.body),1);
        const auto* n=call?expected_id(call->callee):nullptr;
        const auto* addr=call?alloc_call(call->arguments[0],1):nullptr;
        return star.op==TokenKind::OP_STAR&&expected_param_name(expected_id(star.operand),id)&&
            n&&plain_name(n)&&f->definition_ordinal&&element_namespace(f->scope,n,scope,1,1,f->definition_ordinal)&&n->last().identifier==f->name&&
            alloc_builtin(addr,GnuBuiltin::AddressOf)&&
            expected_param_name(expected_id(addr->arguments[0]),d->name->last().identifier);
    }
    static const ClassSpecifier* alloc_spec(const TemplateDecl& t) {
        if(!t.declaration||t.declaration->kind!=DeclKind::Class)return nullptr;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        return spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
    }
    const ClassEntity* alloc_tag(const Scope* owner,const Identifier* id) {
        const auto* entry=id?graph_.names.find(owner,id):nullptr;
        const auto* tag=entry&&entry->type==entry->tag&&!entry->value?entry->tag:nullptr;
        if(!IsClassTemplate(tag)||tag->declared_in!=owner||tag->hidden||tag->invisible||tag->introduced_by_using)return nullptr;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        return c->owner==owner&&c->name==id&&same_type(c->type,tag->type)?c:nullptr;
    }
    const AliasDecl* alloc_member_alias(const ClassEntity* c,const Decl* item,bool templ=false) {
        if(!item||item->kind!=DeclKind::Alias||!step(item->location))return nullptr;
        const auto& a=static_cast<const AliasDecl&>(*item);
        const auto* b=a.declared;
        const auto* q=a.name?graph_.names.find(c->scope,a.name):nullptr;
        if(a.attributes||!q||q->value||q->tag||!b||q->type!=b||!b->entity||b->name!=a.name||
           b->kind!=BindingKind::TypeAlias||b->entity->kind!=(templ?EntityKind::AliasTemplate:EntityKind::Typedef)||
           b->declared_in!=c->scope||b->entity->owner!=c->scope||b->access!=Access::Public||b->aligned_alias||
           b->introduced_by_using||b->invisible||b->hidden!=templ||!same_type(b->type,b->entity->type))return nullptr;
        return &a;
    }
    bool alloc_flag(const Type* t,bool expected) {
        const auto* c=t&&t->kind==TypeKind::Class&&!t->cv?ClassOf(t):nullptr;
        const auto* f=c?c->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->argument_count!=2||!f->arguments||f->dependent||
           !inert_value_patterns_.contains(f->pattern)||!c->empty||!c->complete||f->partial||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation)return false;
        const auto* v=f->arguments[1];const auto* b=f->arguments[0];
        return b&&b->kind==TypeKind::Fundamental&&b->fundamental==FundamentalType::Bool&&!b->cv&&
            v&&v->kind==TypeKind::Value&&!v->entity&&v->bound==uint64_t(expected)&&same_type(v->element,b);
    }
    // Count each written occurrence against its actual cache key. Equivalent
    // dependent parameters can share a key even across two different heads.
    bool alloc_form(const Type* t,const Type* arg,const ClassEntity* primary) {
        const auto* c=t&&t->kind==TypeKind::Class&&!t->cv?ClassOf(t):nullptr;
        const auto* f=c?c->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||!f->dependent||f->argument_count!=1||!f->arguments||
           !same_type(arg,f->arguments[0])||f->pattern!=primary||!primary||c->owner!=primary->owner||
           c->name!=primary->name||f->alias_stand_in||f->explicit_instantiation||f->explicit_specialization||
           f->extern_instantiation||f->partial||f->definition||f->definition_parameters||
           f->definition_state!=FactState::NotStarted||c->scope||c->complete||c->layout!=FactState::NotStarted||
           analyzer_.existing_unary_class_specialization(primary,arg)!=c)return false;
        ++alloc_.forms[c];return true;
    }
    bool alloc_aliases(const ClassEntity* c,const ClassSpecifier* w,const Type* p,bool traits) {
        const Type* types[12]{};
        for(unsigned i=traits?0u:1u;i<(traits?12u:8u);++i) {
            const auto* a=alloc_member_alias(c,w->members[traits?i:i+3]);
            if(!a)return false;
            types[i]=a->declared->type;
            if(!traits&&i==1)alloc_.value_type=a->name;
        }
        if(!same_type(types[1],p)||!same_type(alloc_pointee(types[2]),p)||
           !same_type(alloc_pointee(types[3],false,true),p))return false;
        if(!traits)return wide_unsigned(types[4])&&wide_signed(types[5])&&alloc_flag(types[6],true)&&alloc_flag(types[7],true);
        const auto* v=alloc_pointee(types[4]);
        return alloc_form(types[0],p,alloc_.type)&&v&&IsVoid(v)&&same_type(alloc_pointee(types[5],false,true),v)&&
            wide_signed(types[6])&&wide_unsigned(types[7])&&alloc_flag(types[8],false)&&alloc_flag(types[9],true)&&
            alloc_flag(types[10],false)&&alloc_flag(types[11],true);
    }
    bool alloc_rebind(const TemplateDecl& t,const ClassEntity* c) {
        const auto* w=alloc_spec(t);
        if(!w||w->key!=TokenKind::KW_STRUCT||w->attributes||w->storage||w->pack||w->has_base_clause||
           !plain_name(w->name)||w->name->qualified()||w->members.size!=1)return false;
        const auto* r=alloc_tag(c->scope,w->name->last().identifier);
        const auto* f=r?r->templ:nullptr;
        if(!f||f->definition!=w||!r->scope||r->scope->parent!=f->definition_parameters||
           !r->complete||!r->empty||r->bases||r->members||r->dynamic||r->user_declared_constructor||
           f->partials||f->partial_positions||!alloc_head(t,f->head,f->definition_parameters,c->scope,1,false))return false;
        const auto* a=alloc_member_alias(r,w->members[0]);
        if(!a||!alloc_form(a->declared->type,f->head->parameters[0]->type,c))return false;
        alloc_.rebind=r;return true;
    }
    bool alloc_constructors(const ClassEntity* c,const ClassSpecifier* w) {
        const auto* d=w->members[12];const auto* conversion=w->members[13];
        if(!d||d->kind!=DeclKind::SpecialMember||!conversion||conversion->kind!=DeclKind::Template)return false;
        const auto& ctor=static_cast<const SpecialMemberDecl&>(*d);
        const auto* b=ctor.declared;
        const auto* f=function(b);
        if(!f||!b||b->kind!=BindingKind::Function||b->access!=Access::Public||!binding_identity(b)||
           b->declared_in!=c->scope||!ctor.initializer||ctor.initializer->kind!=InitializerKind::Default||
           ctor.initializer->expression||!ctor.initializer->arguments.empty()||ctor.definition||ctor.attributes||
           !f->constructor||!f->defaulted||!f->is_constexpr||f->is_consteval||!f->defined||f->implicit||
           !f->nothrow||!f->exception_spec||f->noexcept_pending||f->default_arguments||!f->member||
           f->owner!=c->scope||!checked_type(f->type)||f->type->param_count||f->type->variadic||f->body||
           f->scope||f->deleted||f->used||f->odr_use_observations||f->demand_node||f->definition_demanded||
           f->constraint_predicate||f->templated||f->is_explicit||!explicit_abi_supported(f))return false;
        const auto& td=static_cast<const TemplateDecl&>(*conversion);
        if(!td.declaration||td.declaration->kind!=DeclKind::SpecialMember)return false;
        const auto& cd=static_cast<const SpecialMemberDecl&>(*td.declaration);
        const auto* cb=cd.declared;
        const auto* g=function(cb);
        if(!g||!cb||cb->kind!=BindingKind::Function||!binding_identity(cb)||cb->access!=Access::Public||
           cb->declared_in!=c->scope||cd.attributes||!cd.definition||cd.initializer||cd.body.try_block||
           !g->constructor||!g->templated||!g->scope||!g->body||g->body!=&cd.body||!g->body->body||
           g->owner!=c->scope||!g->member||!g->nothrow||!g->exception_spec||g->noexcept_pending||
           g->implicit||g->defaulted||!g->defined||g->deleted||g->instantiated||g->is_consteval||
           g->demand_node||g->demands||g->odr_use_observations||g->used||g->definition_demanded||
           !explicit_abi_supported(g)||!checked_type(g->type)||g->type->param_count!=1||!g->is_constexpr||g->is_explicit||
           !g->body->body->items.empty()||g->body->ctor_initializer||g->constraint_predicate||g->default_arguments||
           !alloc_head(td,HeadOf(g),g->template_parameters,c->scope,1,false)||
           !alloc_form(alloc_pointee(g->type->params[0],true,true),HeadOf(g)->parameters[0]->type,c))return false;
        alloc_.create=f;alloc_.convert=g;
        return alloc_.functions.insert(g).second&&alloc_.functions.insert(f).second;
    }
    static bool alloc_operator(const CallExpr* call,TokenKind op) {
        const auto* n=call?expected_id(call->callee):nullptr;
        return n&&n->global&&n->components.size==1&&n->last().kind==NameComponentKind::Operator&&
            n->last().op==op&&!n->last().array_form&&!n->last().has_arguments;
    }
    bool alloc_failure(const Stmt* body) {
        const auto* block=search_block(body,1);
        const auto* s=block?block->items[0]:nullptr;
        if(!s)return false;
        if(s->kind!=StmtKind::Throw)return alloc_builtin(alloc_call(slot_expression(s),0),GnuBuiltin::Trap);
        const auto* e=static_cast<const ValueStmt&>(*s).value;
        if(!e||e->kind!=ExprKind::FunctionalCast)return false;
        const auto& x=static_cast<const FunctionalCastExpr&>(*e);
        if(x.braced||x.aggregate||!x.arguments.empty()||x.type.size!=1||x.type[0].kind!=DeclSpecKind::Name||
           !plain_name(x.type[0].name)||x.type[0].name->qualified())return false;
        const auto* q=graph_.names.find(alloc_.api,x.type[0].name->last().identifier);
        const auto* tag=q?q->tag:nullptr;
        if(!tag||!tag->entity||tag->entity->kind!=EntityKind::Class||
           !interfaces_.contains(static_cast<const ClassEntity*>(tag->entity)))return false;
        alloc_.length_error=static_cast<const ClassEntity*>(tag->entity);
        return true;
    }
    bool alloc_methods(const ClassEntity* c,const ClassSpecifier* w,const TemplateParameterEntity* p) {
        const auto* make=alloc_function(w->members[14],c->scope,0,1,false,false,false,false,true);
        const auto* drop=alloc_function(w->members[15],c->scope,0,2,false,true);
        if(!make||!drop||make->is_static||drop->is_static||!wide_unsigned(make->type->params[0])||
           !same_type(alloc_pointee(make->type->element),p->type)||!IsVoid(drop->type->element)||
           !same_type(drop->type->params[0],make->type->element)||
           !same_type(drop->type->params[1],make->type->params[0]))return false;
        const auto* count=make->scope->bindings->name;
        const auto& body=make->body->body->items;
        if(!count||body.size!=2||!body[0]||body[0]->kind!=StmtKind::If)return false;
        const auto& branch=static_cast<const IfStmt&>(*body[0]);
        const auto* bound=expected_binary(branch.condition.expression,TokenKind::OP_GT);
        if(!bound||branch.is_constexpr||branch.else_branch||branch.condition.declaration||
           !expected_param_name(expected_id(bound->left),count)||!alloc_failure(branch.then_branch)||
           !alloc_forwarding(alloc_call(bound->right,0),make,alloc_.limit))return false;
        const auto* ret=inert_return(body[1]);
        if(!ret||ret->kind!=ExprKind::Cast)return false;
        const auto& cast=static_cast<const CastExpr&>(*ret);
        const auto* op=alloc_call(cast.operand,1);
        if(!alloc_operator(op,TokenKind::KW_NEW)||cast.cast!=TokenKind::KW_STATIC_CAST||
           !cast.type||!iterator_wrapper(cast.type,make->type->element,p,true))return false;
        const auto* mul=expected_binary(op->arguments[0],TokenKind::OP_STAR);
        const auto& stmts=drop->body->body->items;
        const auto* release=stmts.size==1?alloc_call(slot_expression(stmts[0]),1):nullptr;
        if(!mul||!expected_param_name(expected_id(mul->left),count)||!alloc_extent(mul->right,p->name)||
           !alloc_operator(release,TokenKind::KW_DELETE)||
           !alloc_void_cast(release->arguments[0],drop->scope->bindings->name))return false;
        if(!alloc_.functions.insert(make).second||!alloc_.functions.insert(drop).second)return false;
        alloc_.allocate=make;alloc_.release=drop;return true;
    }
    bool alloc_primary(const TemplateDecl& t,const Scope* owner) {
        const auto* w=alloc_spec(t);
        if(owner!=alloc_.api||!w||w->members.size!=16||!slot_public(w->members[3]))return false;
        const auto* c=inert_record_primary(t,owner,w,1,false,TokenKind::KW_CLASS,false,nullptr,true);
        if(!c||!c->empty||c->member_count||c->members||!c->user_declared_constructor||!c->not_aggregate||
           !w->members[11]||w->members[11]->kind!=DeclKind::Template)return false;
        const auto* p=c->templ->head->parameters[0];
        for(unsigned i=0;i<3;++i)if(!alloc_guard(w->members[i],c->scope,p->name,true,i,c->templ->definition_ordinal))return false;
        if(!alloc_aliases(c,w,p->type,false)||!alloc_rebind(static_cast<const TemplateDecl&>(*w->members[11]),c)||
           !alloc_constructors(c,w)||!alloc_methods(c,w,p))return false;
        alloc_.type=c;return true;
    }
    bool alloc_equality(const TemplateDecl& t,const Scope* owner,bool equal) {
        const auto* f=owner==alloc_.api?alloc_function(&t,owner,2,2,true,true):nullptr;
        if(!f||!f->is_operator||f->operator_token!=(equal?TokenKind::OP_EQ:TokenKind::OP_NE)||
           f->type->element->kind!=TypeKind::Fundamental||f->type->element->fundamental!=FundamentalType::Bool||f->body->body->items.size!=1||
           !inert_bool_literal(inert_return(f->body->body->items[0]),equal))return false;
        for(unsigned i=0;i<2;++i)if(!alloc_form(alloc_pointee(f->type->params[i],true,true),
            HeadOf(f)->parameters[i]->type,alloc_.type))return false;
        return true;
    }
    bool alloc_traits_forward(const TemplateDecl& t,const Scope* owner) {
        if(owner!=alloc_.api||t.declaration->kind!=DeclKind::Class)return false;
        const auto& s=static_cast<const ClassDecl&>(*t.declaration).specifier;
        if(s.kind!=DeclSpecKind::Elaborated||s.keyword!=TokenKind::KW_STRUCT||
           !plain_name(s.name)||s.name->qualified())return false;
        const auto* c=alloc_tag(owner,s.name->last().identifier);
        const auto* f=c?c->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        if(!h||!h->parameters||h->count!=1||!h->parameters[0]||c->scope||c->complete||
           f->definition||f->definition_parameters||f->partials||f->partial_positions!=1||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->pattern||
           !alloc_head(t,h,h->parameters[0]->owner,owner,1,false))return false;
        alloc_.traits=c;return true;
    }
    bool alloc_trait_rebind(const ClassEntity* c,const Decl* d,bool nested) {
        if(!d||d->kind!=DeclKind::Template)return false;
        const auto& td=static_cast<const TemplateDecl&>(*d);
        const auto* alias=alloc_member_alias(c,td.declaration,true);
        if(!alias)return false;
        const auto* entity=static_cast<const AliasTemplateEntity*>(alias->declared->entity);
        const auto* h=entity->head;
        if(!h||!h->parameters||h->count!=1||!h->parameters[0]||h->alias_requests||
           !alloc_head(td,h,h->parameters[0]->owner,c->scope,1,false))return false;
        const auto* type=entity->type;
        if(nested) {
            const auto* outer=ClassOf(type);
            const auto* f=outer?outer->templ:nullptr;
            if(!f||f->argument_count!=1||!f->arguments||!alloc_form(type,f->arguments[0],alloc_.traits))return false;
            type=f->arguments[0];
        }
        return alloc_form(type,h->parameters[0]->type,alloc_.type);
    }
    bool alloc_delegate(const FunctionEntity* f,bool create) {
        const auto* target=create?alloc_.allocate:alloc_.release;
        const auto& body=f->body->body->items;
        if(!target||body.size!=1||!same_type(f->type->element,target->type->element))return false;
        const auto* call=alloc_call(create?inert_return(body[0]):slot_expression(body[0]),create?1:2);
        if(!call||call->callee->kind!=ExprKind::Member)return false;
        const auto& m=static_cast<const MemberExpr&>(*call->callee);
        auto* arg=f->scope->bindings;
        if(m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,target->name)||
           !arg->name||!expected_param_name(expected_id(m.base),arg->name))return false;
        for(unsigned i=0;i<call->arguments.size;++i) {
            arg=arg->next;
            if(!arg||!arg->name||!expected_param_name(expected_id(call->arguments[i]),arg->name)||
               !same_type(f->type->params[i+1],target->type->params[i]))return false;
        }
        return true;
    }
    bool alloc_trait_method(const Decl* d,unsigned i,const ClassEntity* c,const Type* type) {
        // allocate, release, limit, copy-policy, placement, destruction.
        const auto* f=alloc_function(d,c->scope,i==4?2:i==5?1:0,i==0||i==5?2:i==1||i==4?3:1,
                                     i==2,i>=1&&i<=3,i==4,i==5,i==0);
        if(!f||!f->is_static||!same_type(alloc_pointee(f->type->params[0],true,i==2||i==3),type))return false;
        if(!alloc_.functions.insert(f).second)return false;
        if(i<2)return alloc_delegate(f,i==0);
        const auto& body=f->body->body->items;
        if(body.size!=1)return false;
        const auto* b=f->scope->bindings;
        if(i==2)return wide_unsigned(f->type->element)&&alloc_forwarding(alloc_call(inert_return(body[0]),0),f,alloc_.limit);
        if(i==3)return b->name&&same_type(f->type->element,type)&&expected_param_name(expected_id(inert_return(body[0])),b->name);
        if(!IsVoid(f->type->element)||!b->next||!b->next->name)return false;
        const auto* e=slot_expression(body[0]);
        if(i==4) {
            if(!alloc_pack(f,1)||!e||e->kind!=ExprKind::Cast)return false;
            const auto& cast=static_cast<const CastExpr&>(*e);
            return cast.cast==TokenKind::OP_LPAREN&&selector_void_default(cast.type)&&
                alloc_forwarding(alloc_call(cast.operand,2),f,alloc_.build,b->next);
        }
        const auto* p=HeadOf(f)->parameters[0];
        const auto* fn=static_cast<const FunctionDecl*>(static_cast<const TemplateDecl*>(d)->declaration);
        if(!fn->declarator||fn->declarator->suffixes.size!=1||
           !same_type(alloc_pointee(f->type->params[1]),p->type))return false;
        const auto& q=fn->declarator->suffixes[0].qualifiers;
        const auto* nt=q.size==1&&q[0].kind==FunctionQualifierKind::Noexcept?expected_noexcept(q[0].noexcept_operand):nullptr;
        return nt&&NativeStrictTemplateAudit::pending_exception(analyzer_,f,nt)&&
            expected_param_name(expected_id(slot_destructor(nt->operand,p->name,true)),b->next->name)&&
            expected_param_name(expected_id(slot_destructor(e,p->name,true)),b->next->name);
    }
    bool alloc_traits(const TemplateDecl& t,const Scope* owner) {
        const auto* w=alloc_spec(t);
        if(owner!=alloc_.api||!w||w->key!=TokenKind::KW_STRUCT||w->final||w->attributes||w->storage||
           w->pack||w->has_base_clause||!w->bases.empty()||!w->name||w->name->qualified()||
           !invoke_component(w->name->last(),1)||!invoke_tag(alloc_.traits,owner,w->name->last())||
           w->members.size!=20)return false;
        const auto* c=selector_definition(w,t.location);
        const auto* f=c?c->templ:nullptr;
        if(!f||f->role!=TemplateRole::Partial||f->pattern!=alloc_.traits||f->definition!=w||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           f->argument_count!=1||!f->arguments||!c->complete||!c->empty||!c->scope||c->members||c->bases||
           c->owner!=owner||c->user_declared_constructor||c->scope->entity!=c||
           c->scope->parent!=f->definition_parameters||c->layout!=FactState::NotStarted||
           !alloc_head(t,f->head,f->definition_parameters,owner,1,false))return false;
        const auto* p=f->head->parameters[0];
        if(!alloc_form(f->arguments[0],p->type,alloc_.type)||!alloc_aliases(c,w,p->type,true)||
           !alloc_trait_rebind(c,w->members[12],false)||!alloc_trait_rebind(c,w->members[13],true))return false;
        for(unsigned i=0;i<6;++i)if(!alloc_trait_method(w->members[i+14],i,c,f->arguments[0]))return false;
        alloc_.partial=c;
        return true;
    }
    bool alloc_declaration(const TemplateDecl& t,const Scope* owner) {
        using A=DormantAllocator;
        if(!slot_.owner||!tag_mode(owner)||edition_<20||!t.declaration||!t.parameters||t.kind!=DeclKind::Template||
           alloc_.next==A::Done)return false;
        bool ok=false;
        switch(alloc_.next) {
        case A::Limit:   ok=alloc_limit(t,owner);break;
        case A::Build:   ok=alloc_build(t,owner,false);break;
        case A::At:      ok=alloc_build(t,owner,true);break;
        case A::Destroy: ok=alloc_destroy(t,owner);break;
        case A::Primary: ok=alloc_primary(t,owner);break;
        case A::Equal:   ok=alloc_equality(t,owner,true);break;
        case A::Unequal: ok=alloc_equality(t,owner,false);break;
        case A::Forward: ok=alloc_traits_forward(t,owner);break;
        case A::Traits:  ok=alloc_traits(t,owner);break;
        case A::Done:    return false;
        }
        if(!ok)return false;
        if(t.declaration->kind==DeclKind::Function&&
           !alloc_.functions.insert(function(static_cast<const FunctionDecl&>(*t.declaration).declared)).second)return false;
        alloc_.next=static_cast<A::Stage>(unsigned(alloc_.next)+1);
        ++out_.lookup_identity_checks;
        return true;
    }
    static bool alloc_quiet(const FunctionEntity* f) {
        return f&&!f->used&&!f->definition_demanded&&!f->odr_use_observations&&!f->demand_node&&
            !f->demands&&!f->last_demand&&!f->explicit_instantiation&&!f->extern_instantiation&&!f->explicit_specialization;
    }
    bool alloc_concrete(const ClassEntity* c) {
        if(!c||alloc_.next!=DormantAllocator::Done)return false;
        if(alloc_.concrete)return c==alloc_.concrete;
        const auto* f=c->templ;
        if(!f||f->pattern!=alloc_.type||f->role!=TemplateRole::Specialization||f->partial||f->dependent||
           f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||f->alias_stand_in||
           f->argument_count!=1||!f->arguments||c->owner!=alloc_.api||c->name!=alloc_.type->name||
           !checked_type(c->type)||c->type->cv||ClassOf(c->type)!=c)return false;
        const auto* arg=f->arguments[0];
        if(!checked_type(arg)||arg->cv||
           !((arg->kind==TypeKind::Fundamental&&arg->fundamental==FundamentalType::Char)||
             (!c->complete&&arg->kind==TypeKind::Class&&inert_opaque_classes_.contains(ClassOf(arg))))||
           analyzer_.existing_unary_class_specialization(alloc_.type,arg)!=c)return false;
        if(c->complete) {
            if(!c->scope||c->scope->entity!=c||f->definition_state!=FactState::Done||!c->empty||
               c->member_count||c->members||c->bases||c->base_count||c->dynamic||c->polymorphic||c->packed||
               c->alignment_request||!c->user_declared_constructor||!c->destructor||!c->destructor->trivial||
               !c->destructor->implicit||c->destructor->deleted||!alloc_quiet(c->destructor))return false;
            // Instantiation copies the declaration of the converting
            // constructor. Its inner U has a distinct enclosing scope
            // and can share the original allocator<T> specialization.
            const auto* q=graph_.names.find(c->scope,alloc_.create->name);
            unsigned defaulted=0,converted=0;
            for(auto* n=q?q->functions:nullptr;n;n=n->next) {
                const auto* m=function(n->binding);
                if(!m||!step(UINT32_MAX)||m->owner!=c->scope||!m->constructor)return false;
                if(PatternOf(m)==alloc_.create) {
                    if(++defaulted!=1||!m->defaulted||!m->type||m->type->param_count)return false;
                    alloc_.concrete_default=m;
                }else if(PatternOf(m)==alloc_.convert) {
                    const auto* h=HeadOf(m);
                    if(++converted!=1||!alloc_quiet(m)||!h||h->count!=1||!h->parameters||!h->parameters[0]||
                       !m->type||m->type->param_count!=1||!m->type->params||
                       !alloc_form(alloc_pointee(m->type->params[0],true,true),h->parameters[0]->type,alloc_.type))return false;
                }else return false;
            }
            if(!defaulted||!converted)return false;
        }else if(c->scope||f->definition_state!=FactState::NotStarted||c->layout!=FactState::NotStarted)return false;
        alloc_.concrete=c;return true;
    }
    bool alloc_written(const Name* n,const Scope* home,const ClassEntity* c,bool projection) {
        if(!n||n->global||n->dependent_qualifier||n->typename_keyword||n->components.size!=(projection?3u:2u)||
           !invoke_component(n->components[0],0)||!invoke_component(n->components[1],1)||
           !invoke_tag(alloc_.type,alloc_.api,n->components[1])||
           invoke_namespace(graph_.global,n->components[0])!=alloc_.api||
           (projection&&(!invoke_component(n->last(),0)||n->last().identifier!=alloc_.value_type)))return false;
        for(auto* x=home;x!=graph_.global;x=x->parent) {
            if(!x||!step(n->location)||x->directives||graph_.names.find(x,n->components[0].identifier))return false;
        }
        const auto& arg=n->components[1].arguments[0];
        if(arg.pack||arg.fixed_value)return false;
        const auto* p=c->templ->arguments[0];
        if(p->kind==TypeKind::Class) {
            const auto* cls=ClassOf(p);
            const auto* name=arg.type?transform_name(arg.type):expected_id(arg.expression);
            if(projection||home!=graph_.global||!cls||!expected_param_name(name,cls->name))return false;
            const auto* e=graph_.names.find(home,cls->name);
            if(!e||!e->tag||e->tag->entity!=cls)return false;
        }else if(!arg.type||arg.expression||arg.type->specifiers.size!=1||
                 !search_word(arg.type->specifiers[0],TokenKind::KW_CHAR)||
                 !selector_empty_declarator(arg.type->declarator))return false;
        // Reusing a named alias has no class-template request. A second
        // spelling must consume a separate, unsaturated cache hit.
        return ++alloc_.requests<=UINT8_MAX;
    }
    bool alloc_projection(const AliasDecl& a,const Scope* home) {
        const auto* type=a.declared->type;
        if(!type||type->kind!=TypeKind::Fundamental||type->fundamental!=FundamentalType::Char||
           type->cv||home!=graph_.global)return false;
        const auto* c=analyzer_.existing_unary_class_specialization(alloc_.type,type);
        if(!c||!c->complete||!alloc_concrete(c)||!alloc_written(transform_name(a.type),home,c,true))return false;
        const auto* e=graph_.names.find(c->scope,alloc_.value_type);
        const auto* b=e?e->type:nullptr;
        if(!b||!b->entity||b->kind!=BindingKind::TypeAlias||b->entity->kind!=EntityKind::Typedef||
           b->entity->owner!=c->scope||b->declared_in!=c->scope||b->access!=Access::Public||
           b->introduced_by_using||b->hidden||b->invisible||!same_type(type,b->type)||
           !same_type(type,b->entity->type))return false;
        alloc_.projected=true;return true;
    }
    bool alloc_alias(const AliasDecl& a,const Scope* home) {
        const auto* b=a.declared;
        if(alloc_.next!=DormantAllocator::Done||!tag_mode(home)||a.attributes||!a.name||
           !b||b->kind!=BindingKind::TypeAlias||b->declared_in!=home||b->name!=a.name||b->hidden||b->invisible||
           !b->entity||b->entity->kind!=EntityKind::Typedef||b->entity->owner!=home||b->aligned_alias||
           b->introduced_by_using||!binding_identity(b)||b->type->cv)return false;
        if(b->type->kind==TypeKind::Class) {
            if(alloc_.alias||!alloc_concrete(ClassOf(b->type))||
               !alloc_written(transform_name(a.type),home,alloc_.concrete,false))return false;
            alloc_.alias=b;
        }else if(!alloc_projection(a,home))return false;
        ++out_.sdk_inert_type_alias_checks;
        return true;
    }
    bool alloc_local(const VariableEntity* v,const Initializer* init,uint32_t loc,const SimpleDecl& s) {
        if(alloc_.next!=DormantAllocator::Done||alloc_.local_count||!loops_.empty()||!v->defined||v->is_extern||v->is_static||
           v->type->cv||v->alignment_request||v->is_thread_local||v->throwing_initializer||v->is_constexpr||
           v->is_constinit||v->uninitialized||v->asm_gpr||v->structured_binding||v->c_scope_cleanup||
           v->init_capture||v->member||graph_.symbol_attributes(v)||graph_.asm_label(v)||!function_||
           !alloc_concrete(ClassOf(v->type)))return false;
        const auto* c=alloc_.concrete;
        if(s.attributes||s.decomposition||s.declarators.size!=1||s.specifiers.size!=1||
           s.specifiers[0].kind!=DeclSpecKind::Name||!search_scalar_declarator(s.declarators[0].declarator)||
           !expected_param_name(s.declarators[0].declarator->name,v->name))return false;
        const auto* n=s.specifiers[0].name;
        const auto* alias=alloc_.alias;
        if(alias&&expected_param_name(n,alias->name)) {
            if(alias->declared_in!=graph_.global||!same_type(alias->type,v->type))return false;
            for(auto* x=v->owner;x!=graph_.global;x=x->parent)
                if(!x||!step(loc)||x->directives||graph_.names.find(x,alias->name))return false;
        }else if(!alloc_written(n,v->owner,c,false))return false;
        const auto* f=v->constructor;
        if(!c->complete||!f||c->default_constructor!=f||alloc_.concrete_default!=f||PatternOf(f)!=alloc_.create||!f->trivial||
           !f->constructor||!f->defaulted||!f->instantiated||f->implicit||!f->defined||!f->definition_demanded||
           f->deleted||f->body||f->scope||f->type->param_count||!f->nothrow||f->init_count||
           f->odr_use_observations!=1||f->demands||!f->demand_node||!f->demand_node->call||f->demand_node->function!=f||
           !step(loc))return false;
        if(init) {
            if(init->kind!=InitializerKind::Braced||!init->expression||init->expression->kind!=ExprKind::BracedInit||
               !init->arguments.empty()||init->array_copy||init->array_element||init->parenthesized_aggregate)return false;
            const auto& list=static_cast<const BracedInitList&>(*init->expression);
            if(!list.elements.empty()||list.has_c_designators||list.designators||!list.c_designators.empty()||
               list.union_member||list.result_source)return false;
        }
        uint64_t size=0,align=0;
        if(!analyzer_.object_layout(c->type,size,align)||size!=1||align!=1||
           !NativeStrictTemplateAudit::trivial_record(analyzer_,c->type))return false;
        out_.checked_objects.push_back({function_,v,false,nullptr,
            init?NativeStrictEmptyInit::Value:NativeStrictEmptyInit::Default});
        alloc_.initialized=f;alloc_.caller=function_;++alloc_.local_count;
        ++out_.object_layout_checks;++out_.object_lifetime_checks;
        return true;
    }
    bool alloc_class(const ClassEntity* c) const {
        return c&&(c==alloc_.type||c==alloc_.traits||c==alloc_.partial||c==alloc_.rebind);
    }
    bool alloc_related(const FunctionEntity* f) const {
        if(!f)return false;
        if(alloc_.functions.contains(f)||alloc_.functions.contains(f->primary)||
           alloc_.functions.contains(PatternOf(f)))return true;
        const auto* home=f->owner;
        if(!home||home->kind!=ScopeKind::Class||!home->entity||home->entity->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(home->entity);
        return alloc_class(c)||(c->templ&&alloc_class(c->templ->pattern));
    }
    bool alloc_instance(const SpecializationKey& key,const Entity* e) {
        if(alloc_.next==DormantAllocator::Limit)return true;
        if((e->kind==EntityKind::Function&&alloc_related(static_cast<const FunctionEntity*>(e)))||
           (key.primary->kind==EntityKind::Function&&alloc_related(static_cast<const FunctionEntity*>(key.primary))))return false;
        const auto* p=key.primary->kind==EntityKind::Class?static_cast<const ClassEntity*>(key.primary):nullptr;
        const auto* c=e->kind==EntityKind::Class?static_cast<const ClassEntity*>(e):nullptr;
        const auto* f=c?c->templ:nullptr;
        if(!alloc_class(p))return !f||!alloc_class(f->pattern);
        if(!f||f->pattern!=p||f->arguments!=key.arguments||key.count!=1||f->argument_count!=1)return false;
        // A wide alias creates one allocator. The same key can have
        // earlier or later hits from the six stream default arguments.
        if(wide_string_allocator(c))
            return f->dependent_repeats!=UINT8_MAX&&f->dependent_repeats==stream_extra(c);
        const unsigned streams=stream_extra(c)+wide_string_requests(c);
        if(f->dependent_repeats==UINT8_MAX)return false;
        if(c==alloc_.concrete) {
            if(alloc_.concrete_seen||f->dependent||alloc_.requests+streams!=1u+f->dependent_repeats)return false;
            alloc_.concrete_seen=true;return true;
        }
        auto it=alloc_.forms.find(c);
        if(it==alloc_.forms.end())return streams==1u+f->dependent_repeats;
        if(it->second+streams!=1u+f->dependent_repeats)return false;
        alloc_.forms.erase(it);
        return true;
    }
    // A completed allocator specialization can instantiate the two
    // static boolean members of the previously checked T,V template.
    // Track their actual identities. Neither is a runtime load permission.
    bool allocator_boolean_members() {
        if(!slot_.address||!slot_.address->owner||!allocator_rt())return false;
        const ClassEntity* primary=nullptr;
        const VariableEntity* expected[2]={};
        for(const auto* v:analyzer_.demanded_variables()) {
            if(!step(UINT32_MAX)||!v||!v->owner)return false;
            const auto* home=v->owner;
            if(home->kind!=ScopeKind::Class)continue;
            const auto* c=home->entity&&home->entity->kind==EntityKind::Class?
                static_cast<const ClassEntity*>(home->entity):nullptr;
            const auto* f=c?c->templ:nullptr;
            if(!f||!inert_value_patterns_.contains(f->pattern))continue;
            if(!c->complete||c->scope!=home||c->owner!=allocator_rt()||c->owner!=f->pattern->owner||
               c->name!=f->pattern->name||!c->empty||c->members||c->bases||c->dynamic||c->polymorphic||
               f->role!=TemplateRole::Specialization||f->partial||f->explicit_specialization||f->dependent||
               f->explicit_instantiation||f->extern_instantiation||f->argument_count!=2||!f->arguments||
               (primary&&primary!=f->pattern))return false;
            primary=f->pattern;
            const auto* t=f->arguments[0];
            const auto* value=f->arguments[1];
            const auto* a=v->templ;
            if(!t||t->kind!=TypeKind::Fundamental||t->cv||t->fundamental!=FundamentalType::Bool||
               !value||value->kind!=TypeKind::Value||value->entity||!checked_type(value)||value->bound>1||
               !same_type(value->element,t)||!a||!a->pattern||!a->demanded||a->explicit_definition||
               a->argument_count||a->specialization_repeats||a->definition_ordinal||a->bound||
               a->pattern->owner!=primary->scope||a->pattern->name!=v->name||
               v->name!=trivial_copy_value_member(primary)||!v->is_static||v->member||!v->defined||
               !v->inline_member_definition||!v->is_constexpr||!v->is_inline||!const_bool(v->type)||
               !same_type(v->type->unqualified,t)||v->is_extern||v->is_thread_local||v->internal_linkage||
               v->alignment_request||v->throwing_initializer||v->asm_gpr||v->c_linkage||v->constructor||
               v->constant!=ConstantState::Value||v->value.bits!=value->bound||
               graph_.symbol_attributes(v)||graph_.asm_label(v)||
               graph_.object_alias_index.find(v)!=PointerMap::kMissing)return false;
            const auto* member=graph_.names.find(home,v->name);
            const auto* pattern=graph_.names.find(primary->scope,v->name);
            const auto* b=member?member->value:nullptr;
            if(!pattern||!pattern->value||pattern->value->entity!=a->pattern||!b||b->entity!=v||
               b->declared_in!=home||b->kind!=BindingKind::Variable||b->introduced_by_using||
               !binding_identity(b)||expected[value->bound])return false;
            expected[value->bound]=v;
        }
        if(!expected[0]||!expected[1])return false;
        for(const auto* v:expected)out_.boolean_members.push_back(v);
        out_.constant_value_checks+=2;
        return true;
    }
    bool alloc_complete() {
        if(alloc_.next==DormantAllocator::Limit)return true;
        const auto* uses=analyzer_.native_function_uses();
        if(alloc_.concrete&&alloc_.concrete->complete) {
            if(!allocator_boolean_members())return false;
            // Even an unevaluated selected type can cause a full class
            // specialization. Neither allocator method may be demanded.
            const auto* c=alloc_.concrete;
            if(text_owner_.closed) {
                if(!string_heap())return false;
            }else if(!alloc_.local_count&&(!alloc_.projected||!alloc_quiet(alloc_.concrete_default)))return false;
            for(auto* pattern:{alloc_.allocate,alloc_.release}) {
                const auto* e=graph_.names.find(c->scope,pattern->name);
                const auto* row=e?e->functions:nullptr;
                const auto* f=row?function(row->binding):nullptr;
                if(!f||row->next||!alloc_quiet(f)||f->owner!=c->scope||
                   PatternOf(f)!=pattern||!f->instantiated||f->scope||!f->body||
                   f->body->body!=pattern->body->body||f->parameters!=pattern->parameters||
                   f->name!=pattern->name||f->definition_location!=pattern->definition_location)return false;
            }
        }
        if(alloc_.next!=DormantAllocator::Done||!uses||!alloc_.forms.empty()||alloc_.functions.size()!=16||
           alloc_.concrete_seen!=bool(alloc_.concrete)||!alloc_.partial||!alloc_.type||!alloc_.rebind)return false;
        unsigned calls=0,defaults=0,getters=0;
        for(const auto& u:*uses) {
            if(!step(UINT32_MAX)||alloc_related(u.caller))return false;
            if(!alloc_related(u.target))continue;
            if(string_heap_use(u)) {
                if(u.caller)++getters;else ++defaults;
                continue;
            }
            if(u.target!=alloc_.initialized||!u.call||u.caller!=alloc_.caller)return false;
            ++calls;
        }
        for(auto* f:analyzer_.explicit_instantiations())if(!step(UINT32_MAX)||alloc_related(f))return false;
        for(auto* c:analyzer_.explicit_class_instantiations())
            if(!step(UINT32_MAX)||alloc_class(c)||(c&&c->templ&&alloc_class(c->templ->pattern)))return false;
        return calls==alloc_.local_count&&defaults==5u*text_owner_.closed&&
            getters==unsigned(text_owner_.closed);
    }

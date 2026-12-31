// SPDX-License-Identifier: Apache-2.0
// A non-instantiated family of type-erased copyable callback owners.
// Verify the guard, one storage protocol, the dependent invocation type
// and the throwing alias. The declarations cannot authorize a live slot,
// even if a concrete callback happens to have the expected representation.
    struct CallbackMethod {
        const FunctionEntity* fn=nullptr;
        const Identifier* arg[4]{};
        const Identifier* type[2]{};
        const CompoundItems* body=nullptr;
    };
    struct CallbackAdapter {
        const ClassEntity* cls=nullptr;
        const Identifier* name=nullptr;
        CallbackMethod method[13]{};
        bool editor=false,ready=false;
    };
    struct CallbackClients {
        const ClassEntity *primary=nullptr,*storage=nullptr,*failure=nullptr;
        CallbackAdapter parser,editor;
        const AliasTemplateEntity* cvref=nullptr;
        const Type* value=nullptr;
        const ClassEntity* guards[5]{};
        const Expr* query=nullptr;
        const ClassEntity *result=nullptr,*transform=nullptr;
        unsigned mask=0,location=0;
        std::unordered_set<const Entity*> constraints;
        bool key=false;
    } clients_;
    struct Callback {
        const Scope* rt=nullptr;
        const ClassEntity *primary=nullptr,*partial=nullptr,*storage=nullptr,*client=nullptr;
        const ClassEntity *width=nullptr,*check=nullptr,*slot=nullptr,*base=nullptr,*alias=nullptr,*throwing=nullptr;
        const AliasTemplateEntity* forwarding=nullptr;
        const Identifier* inherited=nullptr;
        const Binding* types[5]{};
        const VariableEntity* fields[6]{};
        CallbackMethod owner[30]{},call[18]{};
        uint32_t slot_location=0,check_location=0;
        unsigned keys=0;
        bool storage_ready=false,client_ready=false;
    } callback_;
    bool callback_identity(const ClassEntity* c) const {
        return c&&(c==clients_.primary||c==clients_.parser.cls||c==clients_.editor.cls||
            c==callback_.primary||c==callback_.partial||c==callback_.storage||c==callback_.client);
    }
    bool callback_related(const FunctionEntity* f) const {
        if(!f||!callback_.primary)return false;
        const auto* s=f->owner;
        if(!s||s->kind!=ScopeKind::Class||!s->entity||s->entity->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(s->entity);
        return callback_identity(c)||(c->templ&&callback_identity(c->templ->pattern));
    }
    bool callback_named(const Scope* scope,const Scope* home,const NameComponent& part) {
        if(!home||!home->entity||home->entity->kind!=EntityKind::Namespace||
           !invoke_component(part,0)||part.identifier!=home->entity->name)return false;
        return invoke_namespace(home->parent,part)==home&&element_lookup(scope,home->parent,part.identifier,part.location);
    }
    // A two- or three-parameter class with one trailing Boolean
    // parameter. Do not synthesize or evaluate its dependent default.
    const ClassEntity* callback_primary(const TemplateDecl& td,const Scope* home,const ClassSpecifier* w,bool client) {
        const unsigned n=client?3:2;
        if(td.parameters->parameters.size!=n||!w->has_base_clause||w->bases.size!=1||
           w->key!=(client?TokenKind::KW_CLASS:TokenKind::KW_STRUCT)||!plain_name(w->name)||w->name->qualified()||
           w->final||w->attributes||w->pack||w->storage||w->members.size!=(client?18u:0u))return nullptr;
        const auto* c=selector_definition(w,td.location);
        const auto* f=c?c->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        const auto* s=f?f->definition_parameters:nullptr;
        if(!h||!s||!s->parent||s->parent!=home||s->directives||!c->scope||c->scope->parent!=s||
           !c->scope->entity||c->scope->entity!=c||c->scope->directives||!c->complete||!c->empty||
           c->anonymous||c->dynamic||c->polymorphic||c->members||c->member_count||c->pack||c->packed||
           c->alignment_request||c->may_alias||c->inherits_constructors||c->members_initialized||
           c->dependent_bases!=client||c->user_declared_constructor!=client||!c->has_conversion_functions||
           c->owner!=home||c->name!=w->name->last().identifier||alloc_tag(home,c->name)!=c||
           !checked_type(c->type)||ClassOf(c->type)!=c||c->layout!=FactState::NotStarted||
           f->definition!=w||f->role!=TemplateRole::Template||f->pattern||f->arguments||f->argument_count||
           f->partial||f->explicit_specialization||f->extern_instantiation||f->explicit_instantiation||
           f->alias_stand_in||f->definition_state!=FactState::NotStarted||
           (client&&(f->partials||f->partial_positions))||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           h->count!=n||h->trailing_pack!=n||!h->parameters||!h->default_values)return nullptr;
        for(unsigned i=0;i<n;++i) {
            const auto* p=h->parameters[i];
            const auto* a=td.parameters->parameters[i];
            if(!a||!p||p->owner!=s||(h->defaults&&h->defaults[i])||
               (p->name&&graph_.names.find(c->scope,p->name)))return nullptr;
            if(i+1<n) {
                if(!selector_type_head(a,p,s,i,false,nullptr,h->default_values[i]))return nullptr;
            }else {
                const auto* initial=h->default_values[i];
                if(!initial||!selector_bool_head(a,p,s,client,i,initial))return nullptr;
                if(client?!expected_true(initial):!exchange_trait(initial,h->parameters[0]->name,GnuTrait::IsEnum))
                    return nullptr;
            }
        }
        return c;
    }
    bool callback_guard(const TemplateDecl& td,const Scope* home,const ClassSpecifier* w) {
        auto& cb=callback_;
        const auto* c=callback_primary(td,home,w,false);
        if(!c)return false;
        const auto& base=w->bases[0];
        const auto* n=base.name;
        const auto* b=same_type_base(c,false);
        if(!b||base.dependent||base.has_access||base.pack||base.is_virtual||base.virtual_first||
           !plain_name(n)||n->qualified()||!element_lookup(c->templ->definition_parameters,home->parent,
                                                            n->last().identifier,n->location))return false;
        const auto* e=graph_.names.find(home->parent,n->last().identifier);
        const auto* alias=e?e->type:nullptr;
        if(!alias||alias->kind!=BindingKind::TypeAlias||alias->declared_in!=home->parent||
           alias->introduced_by_using||alias->hidden||alias->invisible||!same_type(alias->type,b->type))return false;
        cb.primary=c;
        cb.rt=home->parent;
        return true;
    }
    bool callback_width(const TemplateDecl& td,const Scope* home,const ClassSpecifier* w) {
        auto& cb=callback_;
        if(!w->members.empty()||!w->has_base_clause||w->bases.size!=1||td.parameters->parameters.size!=1)return false;
        const auto* c=shape_skeleton(td,home,w);
        const auto* f=c?c->templ:nullptr;
        if(!f||f->role!=TemplateRole::Partial||f->pattern!=cb.primary||
           cb.primary->templ->partials||cb.primary->templ->partial_positions!=2||f->next_partial||
           !shape_pattern_head(td,f->head,f->definition_parameters,home,home)||
           !f->arguments||f->argument_count!=2||!f->arguments[1])return false;
        const auto* p=f->head->parameters[0];
        const auto& args=w->name->last().arguments;
        const auto* t=f->arguments[1];
        if(args.size!=2||!selector_written_type_arg(args[0],p->name)||args[1].type||args[1].pack||
           !expected_true(args[1].expression)||!same_type(f->arguments[0],p->type)||
           t->kind!=TypeKind::Value||t->bound!=1||t->entity||!pair_bool(t->element)||
           !NativeStrictTemplateAudit::indexed_class_partial(analyzer_,cb.primary,c,t,budget_))return false;
        const auto& base=w->bases[0];
        const auto* n=base.name;
        const auto* x=graph_.logical_or_bases.find(&base);
        const auto* selected=x&&x->kind==TypeKind::Class?ClassOf(x):nullptr;
        if(!base.dependent||base.has_access||base.is_virtual||base.virtual_first||base.pack||!selected||
           !n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !invoke_component(n->last(),2)||!element_lookup(f->definition_parameters,cb.rt,n->last().identifier,n->location))return false;
        const auto* predicate=alloc_tag(cb.rt,n->last().identifier);
        auto it=same_type_patterns_.find(predicate);
        const auto& target=n->last().arguments;
        const auto* spec=projection_type(target[1].type);
        if(it==same_type_patterns_.end()||!it->second.partial||!wide_string_form(selected,predicate,2,true)||
           target[1].pack||target[1].expression||!spec||!float_fundamental(selected->templ->arguments[1],
                                                                           FundamentalType::UnsignedChar)||
           !projection_alias(f->definition_parameters,*spec,FundamentalType::UnsignedChar)||
           !shape_ref_argument(target[0],selected->templ->arguments[0],p,GnuTrait::UnderlyingType,false))return false;
        cb.partial=c;
        cb.width=selected;
        return true;
    }
    enum class CallbackType { None,Void,Bool,Int,BoolRef,Null,Ptr,Read,Storage,Invoke,Event,Context,
                              Self,Other,Move,Target,Forward,Text,Input };
    // Every parameter is checked twice, first as the declaration writes
    // it, then as the actual type selected in this particular class.
    bool callback_type(CallbackType role,const ClassEntity* c,const Type* type,
                       const Slice<DeclSpecifier>& spec,const Declarator* a,bool result=false,
                       bool is_static=false,const TemplateParameterEntity* parameter=nullptr) {
        using R=CallbackType;using K=TokenKind;
        const auto& cb=callback_;
        const bool cv=role==R::Input||role==R::Read||role==R::Other||role==R::Target;
        const bool ptr=role==R::Input||role==R::Ptr||role==R::Read;
        const bool move=role==R::Move||role==R::Forward;
        const bool ref=role==R::Storage||role==R::BoolRef||role==R::Context||role==R::Target||
                       role==R::Other||role==R::Self||move;
        if(!checked_type(type)||type->cv||spec.size!=1u+unsigned(cv)+unsigned(is_static)||
           (cv&&!search_word(spec[is_static],K::KW_CONST))||(is_static&&!search_word(spec[0],K::KW_STATIC))||
           (a&&(a->attributes||a->c_prototype_star||a->c_nested_type_attributes||a->pack!=PackPosition::None||
               a->pointers.size!=unsigned(ptr||ref)||a->suffixes.size!=unsigned(result))))return false;
        const auto& s=spec[is_static+cv];
        if(ptr||ref) {
            if(!a||type->kind!=(ptr?TypeKind::Pointer:move?TypeKind::RValueReference:TypeKind::LValueReference)||
               !checked_type(type->element)||type->element->cv!=(cv?kConst:0))return false;
            const auto& p=a->pointers[0];
            if(p.kind!=(ptr?K::OP_STAR:move?K::OP_LAND:K::OP_AMP)||p.alternative||p.class_name||
               !p.cv.empty()||p.atomic)return false;
            type=type->element->unqualified;
        }
        switch(role) {
        case R::Void:case R::Ptr:case R::Read:return search_word(s,K::KW_VOID)&&IsVoid(type);
        case R::Bool:case R::BoolRef:return search_word(s,K::KW_BOOL)&&pair_bool(type);
        case R::Int:return search_word(s,K::KW_INT)&&int32(type);
        case R::Null:return s.kind==DeclSpecKind::Decltype&&s.operand&&s.operand->kind==ExprKind::KeywordLiteral&&
            static_cast<const KeywordLiteralExpr*>(s.operand)->keyword==K::KW_NULLPTR&&
            s.operand->facts&&same_type(type,s.operand->facts->type)&&!s.operand->facts->entity&&
            !s.operand->facts->conversion&&s.operand->facts->category==ValueCategory::PRValue&&
            search_type(type,SearchType::Null);
        case R::Self:case R::Move:case R::Other:return view_named(s,c->name)&&same_type(type,c->type);
        case R::Storage:case R::Invoke:{
            const auto* b=cb.types[role==R::Storage];
            return b&&view_named(s,b->name)&&same_type(type,b->type);
        }
        case R::Text:return text_owner_.alias&&text_owner_.narrow&&
            view_named(s,text_owner_.alias->name)&&same_type(type,text_owner_.narrow->type);
        case R::Input:
        case R::Context:case R::Event:
            parameter=c->templ->head->parameters[role==R::Context];
            [[fallthrough]];
        case R::Forward:case R::Target:
            return parameter&&view_named(s,parameter->name)&&same_type(type,parameter->type);
        default:return false;
        }
    }
    bool callback_pointer(const TypeId* id,const Type* type,unsigned role) {
        using R=CallbackType;using K=TokenKind;
        const bool client=role==5;
        const auto* c=client?callback_.client:callback_.storage;
        const unsigned argc=client?4u:role==4?1u:2u;
        const auto* d=id?id->declarator:nullptr;
        if(!d||!d->abstract||d->name||d->suffixes.size!=1||
           !cast_reference_declarator(d->nested,K::OP_STAR,true,false)||
           !checked_type(type)||type->kind!=TypeKind::Pointer||type->cv||!checked_type(type->element))return false;
        const auto* t=type->element;
        const auto& s=d->suffixes[0];
        const auto* args=s.parameters;
        const auto& qualifiers=s.qualifiers;
        if(t->kind!=TypeKind::Function||t->param_count!=argc||!t->params||t->variadic||t->cv||t->function_cv||
           s.kind!=DeclaratorSuffixKind::Function||!args||args->parameters.size!=argc||args->has_defaults||
           args->ellipsis||args->c_prototype_star||qualifiers.size!=1||RequiresClause(&s)||
           qualifiers[0].kind!=FunctionQualifierKind::Noexcept||qualifiers[0].has_operand!=client||
           !callback_type(client?R::Bool:role==4?R::Void:R::Ptr,c,t->element,id->specifiers,d,true))return false;
        const auto* operand=qualifiers[0].noexcept_operand;
        if(client) {
            const auto* flag=c->templ->head->parameters[2];
            const auto* o=t->owner;
            if(!iterator_id(operand,flag->name)||!o||o->kind!=TypeKind::TemplateParameter||
               !o->entity||o->entity->kind!=EntityKind::TemplateParameter)return false;
            const auto* p=static_cast<const TemplateParameterEntity*>(o->entity);
            if(!p->non_type||p->pending||p->qualifier||p->canonical!=p||p->expression!=operand||
               !same_type(p->type,o)||!p->expression_scope||!enclosing_scope(flag->owner,p->expression_scope)||
               !element_lookup(p->expression_scope,flag->owner,flag->name,operand->location))return false;
        }else if(operand||!t->is_nothrow_function())return false;
        const R types[]={role==2||client?R::Read:R::Ptr,client?R::Int:R::Storage,R::Event,R::Context};
        for(unsigned i=0;i<argc;++i) {
            const auto* arg=args->parameters[i];
            const auto* decl=arg?arg->declarator:nullptr;
            if(!arg||arg->default_argument||arg->explicit_object||
               (decl&&(decl->abstract||decl->name||decl->nested))||
               !callback_type(types[i],c,t->params[i],arg->specifiers,decl))return false;
        }
        return true;
    }
    const AliasDecl* callback_alias(const ClassEntity* c,const Decl* item) {
        if(!item||item->kind!=DeclKind::Alias||!step(item->location))return nullptr;
        const auto& d=static_cast<const AliasDecl&>(*item);
        const auto* entry=d.name?graph_.names.find(c->scope,d.name):nullptr;
        const auto* b=d.declared;
        if(!b||!entry||entry->type!=b||entry->value||entry->tag||entry->functions||d.attributes||
           !d.type||!b->entity||b->name!=d.name||b->kind!=BindingKind::TypeAlias||b->declared_in!=c->scope||
           b->entity->kind!=EntityKind::Typedef||b->entity->owner!=c->scope||b->access!=Access::Private||
           b->aligned_alias||b->hidden||b->invisible||b->introduced_by_using||
           !same_type(b->type,b->entity->type))return nullptr;
        return &d;
    }
    bool callback_fields(const ClassSpecifier* w) {
        auto& cb=callback_;
        const auto* c=cb.storage;
        const auto* policy=c->templ->head->parameters[0];
        for(unsigned i=0;i<5;++i) {
            const auto* a=callback_alias(c,w->members[i]);
            if(!a)return false;
            const auto* t=a->declared->type;
            if(i==0) {
                if(!expected_param_name(transform_name(a->type),policy->name)||!same_type(t,policy->type))return false;
            }else if(i==1) {
                const auto* n=transform_name(a->type);
                if(!n||!plain_name(n)||n->global||n->components.size!=2||n->last().identifier!=slot_.store->name||
                   !callback_named(c->scope,slot_.store->owner,n->components[0])||
                   !same_type(t,slot_.store->type))return false;
            }else if(!callback_pointer(a->type,t,i))return false;
            cb.types[i]=a->declared;
        }
        const auto* m=c->members;
        if(c->member_count!=6)return false;
        for(unsigned i=0;i<6;++i) {
            const auto* item=w->members[5+i];
            const auto* v=slot_field(c,item,m,Access::Private);
            if(!v||m->ordinal!=i||v->is_thread_local||v->is_extern||v->is_inline||v->constructor||
               v->is_constexpr||v->templ||graph_.symbol_attributes(v)||graph_.asm_label(v))return false;
            const auto& d=static_cast<const SimpleDecl&>(*item);
            const auto* a=d.declarators[0].declarator;
            if(i==1) {
                if(!cast_reference_declarator(a,TokenKind::OP_STAR,false,false)||
                   !callback_type(CallbackType::Ptr,c,v->type,d.specifiers,a))return false;
            }else {
                const auto* b=cb.types[i==0?1:i==2?0:i-1];
                if(!iterator_name(a,false)||d.specifiers.size!=1||!view_named(d.specifiers[0],b->name)||
                   !same_type(v->type,b->type))return false;
            }
            cb.fields[i]=v;
            m=m->next;
        }
        return !m&&c->last_member==cb.fields[5]->data_member;
    }
    // The receiver accessor may share a spelling with a static trampoline's
    // object or the local snapshot used during reset. Keep every other
    // unqualified lookup distinct from the metadata, operations and types.
    bool callback_unshadowed(const Scope* scope,const Identifier* name,bool receiver) {
        auto* root=callback_.rt->parent;
        if(!root||!root->entity||!name||name==root->entity->name)return false;
        const auto* entry=graph_.names.find(scope,name);
        if(!entry)return true;
        if(!receiver||scope!=callback_.storage->scope||entry->type||entry->tag||
           !entry->functions||entry->functions->next)return false;
        const auto* fn=callback_.storage->templ->definition->members[16];
        return fn&&fn->kind==DeclKind::Function&&
            static_cast<const FunctionDecl*>(fn)->declared==entry->functions->binding;
    }
    bool callback_method(bool client,unsigned i,CallbackType result,CallbackType first=CallbackType::None,
                         CallbackType second=CallbackType::None,CallbackType third=CallbackType::None,
                         CallbackType fourth=CallbackType::None,CallbackAdapter* adapter=nullptr) {
        using R=CallbackType;using K=TokenKind;
        const auto* c=adapter?adapter->cls:client?callback_.client:callback_.storage;
        auto& row=adapter?adapter->method[i]:client?callback_.call[i]:callback_.owner[i];
        const auto* item=c->templ->definition->members[i];
        const bool editor=adapter&&adapter->editor;
        const bool receiver=adapter&&i==(editor?9u:10u);
        const bool invoke=adapter&&i==(editor?11u:12u);
        const bool stat=adapter?editor&&i==1:client?i==3:i<=13;
        const unsigned hcount=adapter?(stat||receiver):client?(i==4?2:i==3||i==15||i==16):(i==18?2:i<=13);
        const bool def=adapter?i==3||(editor?(i==5||i==6):i==9):client&&(i==6||i==8||i==9);
        const bool del=adapter?(i==7||i==8):client?(i==10||i==11):(i==22||i==23);
        const bool ctor=adapter?((i>=3&&i<=6)||receiver):client?(i>=6&&i<=9):(i==20||i==21||i==25||i==26);
        const bool dtor=adapter?!editor&&i==9:!client&&i==24;
        const bool conversion=adapter?i==(editor?10u:11u):i==(client?12:27);
        const bool cv=adapter?(conversion||invoke):conversion||(client?i==17:i==16||i==17);
        const bool pending=!adapter&&client&&(i==3||i==17);
        const bool special=ctor||dtor||conversion;
        const bool exception=!del&&!(adapter&&(stat||invoke));
        const bool initialized=adapter?!editor&&(i==5||i==6):!client&&ctor;
        const auto access=adapter?(stat?Access::Private:Access::Public):client?(i<5?Access::Private:Access::Public):
            i<15?Access::Private:i<19?Access::Protected:Access::Public;
        const R args[]={first,second,third,fourth};
        unsigned count=0;
        while(count<4&&args[count]!=R::None)++count;
        if(!item||!step(item->location)||(hcount&&item->kind!=(receiver?DeclKind::ConstrainedTemplate:DeclKind::Template)))return false;
        const auto* td=hcount?static_cast<const TemplateDecl*>(item):nullptr;
        if(td)item=td->declaration;
        if(!item||item->kind!=(del?DeclKind::Simple:special?DeclKind::SpecialMember:DeclKind::Function))return false;
        const auto* gone=del?static_cast<const SimpleDecl*>(item):nullptr;
        if(gone&&(gone->decomposition||gone->attributes||gone->declarators.size!=1))return false;
        const auto* x=del?&gone->declarators[0]:nullptr;
        const auto* sm=special?static_cast<const SpecialMemberDecl*>(item):nullptr;
        const auto* d=!special&&!del?static_cast<const FunctionDecl*>(item):nullptr;
        const auto* b=del?x->declared:special?sm->declared:d->declared;
        const auto* a=del?x->declarator:special?sm->declarator:d->declarator;
        const auto* f=function(b);
        const auto* t=f?f->type:nullptr;
        if(!f||!f->name||!a||!a->name||a->abstract||a->nested||a->attributes||a->pack!=PackPosition::None||
           a->c_prototype_star||a->c_nested_type_attributes||a->suffixes.size!=1||!binding_identity(b)||
           b->entity!=f||b->declared_in!=c->scope||b->access!=access||b->introduced_by_using||b->hidden||b->invisible||
           b->name!=f->name||!same_type(t,b->type)||!checked_type(t)||f->owner!=c->scope||
           !f->member||f->implicit||!f->defined||f->is_virtual||f->explicit_object||f->is_static!=stat||
           f->constructor!=ctor||f->destructor!=dtor||f->conversion!=conversion||f->is_explicit!=conversion||
           f->is_operator!=(del||invoke)||f->defaulted!=def||f->deleted!=del||f->is_inline==del||f->inline_member==del||
           f->templated!=bool(td)||bool(f->templ)!=bool(td)||f->is_constexpr||f->is_consteval||
           f->nothrow!=(exception&&!pending)||f->exception_spec!=exception||f->noexcept_pending!=pending||
           f->instantiated||f->primary||f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||
           f->instantiation!=FactState::NotStarted||f->default_arguments||f->contracts||f->constraint_predicate||
           f->used||f->definition_demanded||f->odr_use_observations||f->demand_node||f->demands||f->last_demand||
           f->noreturn||f->naked||f->always_inline||f->gnu_inline||f->unavailable||f->overloadable||f->c_linkage||
           !explicit_abi_supported(f)||graph_.symbol_attributes(f)||graph_.throw_specification(f)||
           t->kind!=TypeKind::Function||t->cv||t->function_cv!=(cv?kConst:0)||t->variadic||
           t->param_count!=count||(count&&!t->params)||!f->parameters||f->parameters->parameters.size!=count||
           f->parameters->ellipsis||f->parameters->has_defaults||f->parameters->c_prototype_star)return false;
        if(td) {
            const auto* h=HeadOf(f);
            const auto* s=f->template_parameters;
            if(!s||s->parent!=c->scope||!td->parameters||td->parameters->parameters.size!=hcount||
               bool(TemplateConstraint(*td))!=receiver||!h||h->count!=hcount||h->trailing_pack!=hcount||
               (receiver?!client_constraint(c,f,*td):!shape_pattern_head(*td,h,s,c->scope,c->scope)))return false;
            for(unsigned j=0;j<hcount;++j) {
                const auto* p=h->parameters[j];
                if(!p||p->depth!=1||!p->name||graph_.names.find(c->scope,p->name))return false;
                row.type[j]=p->name;
            }
        }
        const auto& sig=a->suffixes[0];
        const auto& q=sig.qualifiers;
        const auto& specs=del?gone->specifiers:special?sm->specifiers:d->specifiers;
        if(sig.kind!=DeclaratorSuffixKind::Function||sig.parameters!=f->parameters||RequiresClause(&sig)||
           q.size!=unsigned(cv)+unsigned(exception)||(cv&&(q[0].kind!=FunctionQualifierKind::Cv||q[0].token!=K::KW_CONST))||
           (exception&&(q[cv].kind!=FunctionQualifierKind::Noexcept||q[cv].has_operand!=pending||
             (pending?!iterator_id(q[cv].noexcept_operand,c->templ->head->parameters[2]->name):
                      bool(q[cv].noexcept_operand))))||a->name->qualified()||a->name->components.size!=1||
           a->name->typename_keyword||(d&&d->attributes)||(sm&&sm->attributes))return false;
        const auto& name=a->name->last();
        if(special) {
            if(sm->name!=a->name||!a->pointers.empty()||sm->definition==def||specs.size!=unsigned(conversion)||
               name.has_arguments||name.template_keyword||bool(sm->initializer)!=def)return false;
            if(conversion) {
                const auto* x=projection_type(name.conversion);
                if(!search_word(specs[0],K::KW_EXPLICIT)||name.kind!=NameComponentKind::Conversion||
                   !pair_bool(t->element)||!x||!search_word(*x,K::KW_BOOL))return false;
            }else if(!IsVoid(t->element)||(ctor?!expected_param_name(sm->name,c->name):
                name.kind!=NameComponentKind::Destructor||name.destructor_decltype||name.identifier!=c->name))return false;
        }else {
            if((del||invoke)?(name.kind!=NameComponentKind::Operator||name.op!=(del?K::OP_ASS:K::OP_LPAREN)||name.alternative||
                    f->operator_token!=name.op||name.template_keyword||name.has_arguments):
                   !expected_param_name(a->name,f->name))return false;
            if(!callback_type(result,c,t->element,specs,a,true,stat))return false;
        }
        if(del||def) {
            const auto* init=del?x->initializer:sm->initializer;
            if(!init||init->kind!=(del?InitializerKind::Delete:InitializerKind::Default)||init->expression||
               !init->arguments.empty()||f->body||f->scope||f->deletion_diagnostic)return false;
        }else {
            if(!f->body||f->body!=(special?&sm->body:&d->body)||!f->body->body||f->body->try_block||
               bool(f->body->ctor_initializer)!=initialized||f->body->reserved_call||!f->scope||
               f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||f->scope->directives||
               f->scope->parent!=(td?f->template_parameters:c->scope)||f->definition_location!=item->location+1)return false;
            row.body=&f->body->body->items;
            if(row.body->size>10)return false;
            for(const auto* s:*row.body)if(!s||s->selection_init||!step(s->location))return false;
        }
        auto* arg=f->scope?f->scope->bindings:nullptr;
        for(unsigned j=0;j<count;++j) {
            const auto* p=f->parameters->parameters[j];
            const auto* ad=p?p->declarator:nullptr;
            const bool named=!def&&!del&&args[j]!=R::Null;
            if(!p||p->explicit_object||p->default_argument||(ad&&ad->nested)||
               !callback_type(args[j],c,t->params[j],p->specifiers,ad,false,false,
                              td?HeadOf(f)->parameters[hcount-1]:nullptr))return false;
            if(!named) {
                if(ad&&(ad->abstract||ad->name))return false;
                if(args[j]==R::Null) {
                    if(!arg||arg->name||arg->kind!=BindingKind::Parameter||arg->declared_in||!arg->entity||arg->entity->name||arg->entity->owner!=f->scope||
                       !same_type(arg->type,t->params[j]))return false;
                    arg=arg->next;
                }
                continue;
            }
            if(!ad||ad->abstract||!arg||!arg->name||!expected_param_name(ad->name,arg->name)||
               !exchange_parameter(f->scope,arg,arg->name,t->params[j])||
               !callback_unshadowed(c->scope,arg->name,!client&&stat&&j==0))
                return false;
            row.arg[j]=arg->name;
            arg=arg->next;
        }
        if(arg)return false;
        row.fn=f;
        return true;
    }
#include "sema/native_strict_callback_lifetime.inc"
#include "sema/native_strict_callback_dispatch.inc"
    bool callback_owner(const TemplateDecl& td,const Scope* home,const ClassSpecifier* w) {
        using R=CallbackType;
        if(w->members.size!=30||!w->members[15]||w->members[15]->kind!=DeclKind::Access||
           static_cast<const AccessDecl*>(w->members[15])->access!=TokenKind::KW_PROTECTED||
           !slot_public(w->members[19]))return false;
        const auto* c=inert_record_primary(td,home,w,1,false,TokenKind::KW_CLASS,false,nullptr,false,false,
                                           CallableRecord::Reference);
        if(!c||!c->user_declared_constructor)return false;
        callback_.storage=c;
        if(!callback_fields(w)||!callback_method(false,11,R::Ptr,R::Read,R::Storage)||
           !callback_method(false,12,R::Ptr,R::Ptr,R::Storage)||!callback_method(false,13,R::Void,R::Ptr)||
           !callback_method(false,14,R::Void)||!callback_method(false,16,R::Read)||
           !callback_method(false,17,R::Invoke)||!callback_method(false,18,R::Bool,R::Forward,R::Invoke)||
           !callback_method(false,20,R::Void)||!callback_method(false,21,R::Void,R::Null)||
           !callback_method(false,22,R::Self,R::Other)||!callback_method(false,23,R::Self,R::Move)||
           !callback_method(false,24,R::Void)||!callback_method(false,25,R::Void,R::Other)||
           !callback_method(false,26,R::Void,R::Move)||!callback_method(false,27,R::Bool)||
           !callback_method(false,28,R::Bool,R::Other)||!callback_method(false,29,R::Void))return false;
        return true;
    }
    bool callback_subject(const TemplateDecl& td,const Scope* home,const ClassSpecifier* w) {
        using R=CallbackType;
        const auto* c=callback_primary(td,home,w,true);
        if(!c||!slot_public(w->members[5]))return false;
        callback_.client=c;
        if(!callback_method(true,3,R::Bool,R::Read,R::Int,R::Event,R::Context)||
           !callback_method(true,4,R::Bool,R::Forward)||!callback_method(true,6,R::Void)||
           !callback_method(true,7,R::Void,R::Null)||!callback_method(true,8,R::Void,R::Other)||
           !callback_method(true,9,R::Void,R::Move)||!callback_method(true,10,R::Self,R::Other)||
           !callback_method(true,11,R::Self,R::Move)||!callback_method(true,12,R::Bool)||
           !callback_method(true,13,R::Void)||!callback_method(true,14,R::Bool,R::Other)||
           !callback_method(true,15,R::Bool,R::Forward)||!callback_method(true,16,R::Bool,R::Target)||
           !callback_method(true,17,R::Bool,R::BoolRef,R::Int,R::Event,R::Context))return false;
        return true;
    }
    bool callback_invoke_type(const Name* n,const Scope* scope,const Type* actual,const ClassEntity*& selected) {
        const auto* owner=callback_.storage;
        if(!n||n->global||n->dependent_qualifier||n->typename_keyword||n->components.size!=2||
           !callback_named(scope,owner->owner,n->components[0])||n->last().identifier!=owner->name||
           !invoke_component(n->last(),1)||!actual||actual->kind!=TypeKind::Class||actual->cv)return false;
        const auto* c=ClassOf(actual);
        const auto& a=n->last().arguments[0];
        if(!wide_string_form(c,owner,1,true)||a.pack||a.expression||
           c->templ->specialization_location!=n->last().location||
           !callback_pointer(a.type,c->templ->arguments[0],5))return false;
        selected=c;
        return true;
    }
    bool callback_base(const ClassSpecifier* w) {
        auto& cb=callback_;
        const auto* c=cb.client;
        const auto& base=w->bases[0];
        const auto* alias=callback_alias(c,w->members[2]);
        if(!alias||!base.dependent||!base.has_access||base.access!=TokenKind::KW_PRIVATE||
           base.virtual_first||base.is_virtual||base.pack||c->bases||c->base_count||
           !callback_invoke_type(base.name,c->templ->definition_parameters,graph_.logical_or_bases.find(&base),cb.base)||
           !callback_invoke_type(invocation_name(alias->type),c->scope,alias->declared->type,cb.alias)||
           cb.base==cb.alias)return false;
        cb.inherited=alias->name;
        const auto* h=c->templ->head;
        const auto* p=h->parameters[0];
        const auto* guard=alloc_condition(w->members[0]);
        const auto* n=expected_id(guard);
        const auto* thing=same_type_base(cb.primary,false);
        if(!thing||!n||n->global||n->typename_keyword||!n->dependent_qualifier||n->components.size!=3||
           !callback_named(c->scope,cb.primary->owner,n->components[0])||
           !invoke_component(n->components[1],1)||n->components[1].identifier!=cb.primary->name||
           !selector_written_type_arg(n->components[1].arguments[0],p->name)||
           !invoke_component(n->last(),0)||n->last().identifier!=trivial_copy_value_member(thing->templ->pattern)||
           !alloc_guard(w->members[1],c->scope,h->parameters[1]->name,false,1,0))return false;
        cb.check_location=n->components[1].location;
        cb.check=analyzer_.existing_unary_class_specialization(cb.primary,p->type);
        if(!wide_string_form(cb.check,cb.primary,2,true)||cb.check->templ->specialization_location!=cb.check_location||
           !same_type(cb.check->templ->arguments[0],p->type))return false;
        const auto* initial=cb.check->templ->arguments[1];
        if(!initial||initial->kind!=TypeKind::TemplateParameter||!initial->entity||
           initial->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* form=static_cast<const TemplateParameterEntity*>(initial->entity);
        return form->non_type&&form->canonical==form&&!form->pending&&!form->qualifier&&!form->pack&&
            !form->template_template&&same_type(form->type,initial)&&form->expression&&
            exchange_trait(form->expression,p->name,GnuTrait::IsEnum);
    }
    bool callback_facade(const TemplateDecl& td,const Scope* home) {
        auto& cb=callback_;
        const auto& d=static_cast<const AliasDecl&>(*td.declaration);
        const auto* alias=endpoint_alias(d,home,2);
        if(!alias||alias->stand_in||alias->head->alias_requests>1||!alias->type||
           alias->type->kind!=TypeKind::Class||alias->type->cv)return false;
        const auto* h=alias->head;
        const auto* s=h->parameters[0]->owner;
        const auto* c=ClassOf(alias->type);
        const auto* n=invocation_name(d.type);
        if(!shape_pattern_head(td,h,s,home,home)||!n||n->global||n->dependent_qualifier||n->typename_keyword||
           n->components.size!=1||!invoke_component(n->last(),3)||!invoke_tag(cb.client,home,n->last())||
           !element_lookup(s,home,cb.client->name,n->location)||!wide_string_form(c,cb.client,3,true)||
           c->templ->specialization_location!=n->last().location)return false;
        for(unsigned j=0;j!=2;++j)
            if(!selector_written_type_arg(n->last().arguments[j],h->parameters[j]->name)||
               !same_type(c->templ->arguments[j],h->parameters[j]->type))return false;
        const auto& last=n->last().arguments[2];
        const auto* flag=c->templ->arguments[2];
        if(last.pack||last.type||!last.expression||last.expression->kind!=ExprKind::KeywordLiteral||
           static_cast<const KeywordLiteralExpr*>(last.expression)->keyword!=TokenKind::KW_FALSE||
           !flag||flag->kind!=TypeKind::Value||flag->entity||flag->bound||!pair_bool(flag->element))return false;
        cb.throwing=c;
        cb.forwarding=alias;
        return true;
    }
    bool callback_slot() {
        auto& cb=callback_;
        const auto& method=cb.owner[18];
        if(!method.body||method.body->size!=10)return false;
        const auto* item=slot_declaration((*method.body)[0]);
        if(!item||!slot_assertion(item,method.type[0],true))return false;
        const auto* n=expected_id(alloc_condition(item));
        if(!n||!callback_named(method.fn->scope,slot_.guard->owner,n->components[0]))return false;
        const auto* type=HeadOf(method.fn)->parameters[0]->type;
        cb.slot=analyzer_.existing_unary_class_specialization(slot_.guard,type);
        cb.slot_location=n->components[1].location;
        if(!wide_string_form(cb.slot,slot_.guard,1,true)||
           !same_type(cb.slot->templ->arguments[0],type)||same_type(type,slot_.construct_parameter)||
           cb.slot->templ->specialization_location!=cb.slot_location)return false;
        return true;
    }
#include "sema/native_strict_callback_client.inc"
    bool callback_declaration(const TemplateDecl& td,const Scope* home) {
        if(!slot_.owner||td.kind!=DeclKind::Template||!tag_mode(home)||!td.declaration||
           !td.parameters||TemplateConstraint(td))return false;
        auto& cb=callback_;
        if(td.declaration->kind==DeclKind::Alias)
            return cb.client&&!cb.forwarding&&home==cb.rt&&callback_facade(td,home);
        if(td.declaration->kind!=DeclKind::Class)return false;
        const auto& d=static_cast<const ClassDecl&>(*td.declaration);
        const auto* w=d.specifier.kind==DeclSpecKind::Class?d.specifier.class_specifier:nullptr;
        if(cb.forwarding&&callback_client(td,home,d.specifier))return true;
        if(!w||!step(td.location))return false;
        if(!cb.primary)return home->parent==slot_.owner->owner&&callback_guard(td,home,w);
        if(!cb.partial)return home==cb.primary->owner&&callback_width(td,home,w);
        if(!cb.storage)return cb.storage_ready=home==cb.primary->owner&&callback_owner(td,home,w)&&
            callback_slot()&&callback_lifetime();
        if(!cb.client)return cb.client_ready=cb.storage_ready&&home==cb.rt&&callback_subject(td,home,w)&&
            callback_base(w)&&callback_dispatch();
        return false;
    }
    bool callback_instance(const SpecializationKey& key,const Entity* entity) {
        auto& cb=callback_;
        if(!entity||!key.primary)return false;
        const auto* target=entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(entity):nullptr;
        const auto* primary=key.primary->kind==EntityKind::Class?static_cast<const ClassEntity*>(key.primary):nullptr;
        if(entity->kind==EntityKind::Function&&callback_related(static_cast<const FunctionEntity*>(entity)))return false;
        if(key.primary->kind==EntityKind::Function&&callback_related(static_cast<const FunctionEntity*>(key.primary)))return false;
        if(!client_key(target,key))return false;
        if(target&&target==clients_.storage) {
            const auto* f=target->templ;
            if(clients_.key||!f||key.primary!=cb.storage||key.count!=1||key.arguments!=f->arguments||
               f->dependent_repeats!=1)return false;
            clients_.key=true;
            return true;
        }
        if(target&&target==cb.check)return wide_string_keys(key,target,cb.keys);
        const ClassEntity* forms[]={cb.width,cb.slot,cb.base,cb.alias,cb.throwing};
        for(unsigned i=0;i<5;++i)if(target&&target==forms[i]) {
            const auto* f=target->templ;
            const unsigned bit=4u<<i;
            if(!f||key.primary!=f->pattern||key.count!=f->argument_count||
               key.arguments!=f->arguments||f->dependent_repeats||cb.keys&bit)return false;
            cb.keys|=bit;
            return true;
        }
        return !callback_identity(primary)&&!callback_identity(target)&&
            !(target&&target->templ&&callback_identity(target->templ->pattern));
    }
    bool callback_finish() {
        const auto& cb=callback_;
        if(!cb.primary)return true;
        if(!cb.partial||!cb.storage_ready||!cb.client_ready||!cb.forwarding||cb.keys!=127||!client_finish())return false;
        out_.lookup_identity_checks+=7;
        return true;
    }

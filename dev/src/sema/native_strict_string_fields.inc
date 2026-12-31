// SPDX-License-Identifier: Apache-2.0
// Match the policy aliases, bounded payload and the single backing store
// of the non-emitted character specialization. Do not query its layout.
#include "sema/native_strict_string_layout.inc"
    bool string_member_alias(const ClassEntity* c,const Decl* d,const Binding* b,unsigned i) {
        if(!d||!b||unit_alias(d,c)!=b||!step(d->location)||!checked_type(b->type)||
           !same_type(b->type,b->entity->type))return false;
        const auto* t=static_cast<const AliasDecl*>(d)->type;
        const auto* ch=c->templ->arguments[0];
        if(i<2) {
            const auto* n=invocation_name(t);
            return n&&!n->global&&!n->dependent_qualifier&&!n->typename_keyword&&n->components.size==1&&
                unit_argument(n->last())==0&&invoke_tag(i?alloc_.type:units_.policy,c->owner,n->last())&&
                same_type(b->type,c->templ->arguments[i+1]);
        }
        if(i<=4) {
            if(!selector_empty_declarator(t->declarator)||t->specifiers.size!=1)return false;
            if(i==2)return same_type(b->type,ch)&&search_word(t->specifiers[0],TokenKind::KW_CHAR);
            return view_width(t->specifiers[0],b->type,i==4);
        }
        const bool ref=i<=6,con=i%2==0;
        return same_type(alloc_pointee(b->type,ref,con),ch)&&t->specifiers.size==1u+con&&
            (!con||search_word(t->specifiers[0],TokenKind::KW_CONST))&&
            search_word(t->specifiers[con],TokenKind::KW_CHAR)&&
            cast_reference_declarator(t->declarator,ref?TokenKind::OP_AMP:TokenKind::OP_STAR,true,false);
    }
    const VariableEntity* string_constant(const ClassEntity* c,const Decl* item,const Binding* b,
                                          const Binding* size,bool limit) {
        using K=TokenKind;
        if(!b||!b->entity||b->kind!=BindingKind::Variable||b->entity->kind!=EntityKind::Variable||
           b->access!=(limit?Access::Private:Access::Public)||b->declared_in!=c->scope||
           b->introduced_by_using||!binding_identity(b)||!item||item->kind!=DeclKind::Simple||
           !step(item->location))return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*item);
        if(d.attributes||d.decomposition||d.declarators.size!=1||d.specifiers.size!=3||
           !search_word(d.specifiers[0],K::KW_STATIC)||!search_word(d.specifiers[1],K::KW_CONSTEXPR)||
           !view_named(d.specifiers[2],size->name))return nullptr;
        const auto& x=d.declarators[0];const auto* a=x.initializer;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(x.declared!=b||!a||!probe_name(x.declarator,b,c->scope,false)||a->kind!=InitializerKind::Assign||
           !a->arguments.empty()||!a->expression||v->member_initializer!=a||v->owner!=c->scope||!v->name||
           v->name!=b->name||!v->is_static||!v->is_constexpr||v->member||v->is_thread_local||
           v->is_extern||v->is_mutable||v->bit_field||v->constructor||v->asm_gpr||v->alignment_request||
           v->constant_deferred||v->constant!=ConstantState::Value||
           v->value.bits!=(limit?(UINT64_MAX>>1)-64:UINT64_MAX)||!checked_type(v->type)||
           v->type->cv!=kConst||!same_type(v->type->unqualified,size->type)||
           graph_.symbol_attributes(v)||graph_.asm_label(v))return nullptr;
        return v;
    }
    bool string_fields(const ClassEntity* c,const ClassSpecifier* w) {
        using K=TokenKind;
        auto& row=text_owner_;
        const auto& m=w->members;
        if(!slot_public(m[0])||!slot_public(m[22])||!m[13]||m[13]->kind!=DeclKind::Access||
           static_cast<const AccessDecl*>(m[13])->access!=K::KW_PRIVATE)return false;
        auto* b=c->scope->bindings;
        const Binding* size=nullptr;
        for(unsigned i=0;i<11;++i,b=b->next) {
            if(!string_member_alias(c,m[1+i],b,i))return false;
            if(i==3)size=b;
        }
        for(unsigned i=0;i<2;++i,b=b->next) {
            const auto* v=string_constant(c,m[i?15:12],b,size,i!=0);
            if(!v)return false;
            row.limits[i]=v;
        }
        if(!m[14]||m[14]->kind!=DeclKind::Simple||!strings_.owner)return false;
        const auto& fr=static_cast<const SimpleDecl&>(*m[14]);
        if(fr.attributes||fr.decomposition||!fr.declarators.empty()||fr.specifiers.size!=2||
           !search_word(fr.specifiers[0],K::KW_FRIEND)||fr.specifiers[1].kind!=DeclSpecKind::Elaborated||
           fr.specifiers[1].keyword!=K::KW_STRUCT)return false;
        const auto* n=fr.specifiers[1].name;
        if(!plain_name(n)||n->last().identifier!=strings_.owner->name||
           !element_namespace(c->scope,n,strings_.owner->owner,2,1,row.point))return false;
        const auto* v=slot_field(c,m[16],c->members,Access::Private);
        if(!v||!b||v!=b->entity||v->bit_field||v->is_thread_local||v->constructor||v->asm_gpr||
           graph_.symbol_attributes(v)||graph_.asm_label(v))return false;
        const auto* cls=ClassOf(v->type);
        const auto& d=static_cast<const SimpleDecl&>(*m[16]);
        if(!cls||!inline_owners_.contains(cls)||cls->owner!=strings_.owner->owner||
           cls->member_count!=6||d.specifiers.size!=1||d.specifiers[0].kind!=DeclSpecKind::Name)return false;
        const auto* id=d.specifiers[0].name;
        if(!plain_name(id)||id->last().identifier!=cls->name||
           !element_namespace(c->scope,id,cls->owner,2,1,row.point))return false;
        row.store=cls;row.storage=v;
        return true;
    }
    bool string_definition(const TemplateDecl& t,const Scope* owner,const ClassSpecifier* w) {
        auto& s=text_owner_;
        if(!s.primary||s.narrow||!w||!step(t.location)||s.primary->owner!=owner||
           !strings_.owner||!throw_.helper||w->key!=TokenKind::KW_CLASS||w->final||w->storage||
           w->attributes||w->pack||w->has_base_clause||!w->bases.empty()||w->members.size!=145||
           !w->members[1]||w->members[1]->kind!=DeclKind::Alias)return false;
        const auto* n=w->name;
        const auto* b=static_cast<const AliasDecl*>(w->members[1])->declared;
        const auto* scope=b?b->declared_in:nullptr;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !invoke_tag(s.primary,owner,n->last())||!scope||!scope->entity||scope->entity->kind!=EntityKind::Class||
           scope->parent!=owner||scope->kind!=ScopeKind::Class||scope->directives)return false;
        const auto* c=static_cast<const ClassEntity*>(scope->entity);
        const auto* f=c->templ;
        if(!f||c->scope!=scope||c->key!=w->key||c->owner!=owner||c->name!=s.primary->name||
           !c->complete||c->empty||c->anonymous||c->dynamic||c->polymorphic||!c->has_conversion_functions||
           c->member_count!=1||!c->members||c->members->next||c->members_initialized||
           !c->user_declared_constructor||c->inherits_constructors||c->contains_volatile_or_union||
           c->base_count||c->bases||c->dependent_bases||c->pack||c->packed||c->may_alias||c->alignment_request||
           !checked_type(c->type)||c->type->cv||ClassOf(c->type)!=c||
           c->type->target!=target_model::Target::Linux||f->pattern!=s.primary||!f->explicit_specialization||
           f->definition_state!=FactState::Done||f->dependent||f->partial||f->explicit_instantiation||
           f->extern_instantiation||f->role!=TemplateRole::Specialization||f->definition||f->head||
           !string_policy_arguments(n->last(),c)||s.policy!=units_.narrow||
           NativeStrictTemplateAudit::existing_family(analyzer_,s.primary,f->arguments,3)!=c)return false;
        if(!s.first)s.first=n->last().location;
        s.point=unit_point(c);
        if(!s.point||!isolated_at(owner,s.point)||f->specialization_location!=s.first||
           (s.abi_type&&s.abi_type!=c)||!string_fields(c,w)||!string_cached_layout(c))return false;
        s.narrow=c;s.written=w;
        return string_members();
    }

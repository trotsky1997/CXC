// SPDX-License-Identifier: Apache-2.0
// The conversion state is a fixed, declaration-only record. Its tag is
// also used by the character policy before the typedef in some units.
    struct MultibyteState {
        const ClassEntity* record=nullptr;
        const Binding* alias=nullptr;
        bool forward=false;
    } mb_;
    const ClassEntity* multibyte_type(const Name* name) {
        if(!plain_name(name)||name->qualified()||name->typename_keyword)return nullptr;
        const auto* entry=graph_.names.find(graph_.global,name->last().identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||entry->type!=tag||entry->value||entry->functions||tag->kind!=BindingKind::Type||
           !tag->entity||tag->entity->kind!=EntityKind::Class||tag->hidden||tag->invisible||
           tag->dependent||tag->introduced_by_using||tag->declared_in!=graph_.global||!binding_identity(tag))
            return nullptr;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        if(!c->complete||!c->scope||c->scope->directives||c->scope->entity!=c||c->scope->parent!=graph_.global||
           c->key!=TokenKind::KW_STRUCT||c->name!=tag->name||c->owner!=graph_.global||c->anonymous||c->templ||
           c->is_final||c->storage||c->packed||c->pack||c->alignment_request||c->may_alias||c->members_initialized||
           c->user_declared_constructor||c->declared_copy_kinds||c->inherits_constructors||c->has_conversion_functions||
           c->base_count||c->bases||c->dynamic||c->polymorphic||c->contains_volatile_or_union||c->member_count!=4||
           !c->members||!checked_type(c->type)||!same_type(tag->type,c->type)||ClassOf(c->type)!=c||
           c->type->kind!=TypeKind::Class||c->type->cv||c->type->target!=target_model::Target::Linux||
           (mb_.record&&c!=mb_.record))return nullptr;
        return c;
    }
    bool multibyte_forward(const ClassDecl& d,const Scope* owner) {
        const auto& spec=d.specifier;
        if(owner!=graph_.global||mb_.forward||!tag_mode(owner)||spec.kind!=DeclSpecKind::Elaborated||
           spec.keyword!=TokenKind::KW_STRUCT)return false;
        const auto* c=multibyte_type(spec.name);
        if(!c)return false;
        mb_.record=c;
        mb_.forward=true;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool multibyte_field(const ClassEntity* c,const DataMember* m,const Decl* raw,unsigned i) {
        using K=TokenKind;
        if(!m||!raw||!step(raw->location)||raw->kind!=DeclKind::Simple||!m->variable||m->access!=Access::Public||
           m->ordinal!=i||m->offset!=(i?8*(i+3):0)||m->bit_field||m->packed||m->overlapping)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*raw);
        if(decl.attributes||decl.decomposition||decl.specifiers.size!=2||decl.declarators.size!=1||
           !search_word(decl.specifiers[0],K::KW_UNSIGNED)||
           !search_word(decl.specifiers[1],i==3?K::KW_SHORT:K::KW_CHAR))return false;
        const auto& x=decl.declarators[0];
        const auto* b=x.declared;
        if(!b||x.initializer||b->entity!=m->variable||b->kind!=BindingKind::Variable||!b->name||
           b->access!=Access::Public||b->entity->kind!=EntityKind::Variable||b->entity->owner!=c->scope||
           b->entity->name!=b->name||!binding_identity(b)||!probe_name(x.declarator,b,c->scope,!i)||
           !same_type(b->type,b->entity->type)||!checked_type(b->type)||b->type->cv)return false;
        const auto* slot=graph_.names.find(c->scope,b->name);
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!slot||slot->value!=b||slot->type||slot->functions||!v->member||v->data_member!=m||
           v->member_initializer||v->alignment_request||v->bit_field||v->is_mutable||v->is_static||v->is_extern||
           v->is_thread_local||v->constructor||v->is_constinit||v->is_constexpr||v->asm_gpr||
           graph_.asm_label(v)||graph_.symbol_attributes(v))return false;
        if(!i) {
            const auto& suffix=x.declarator->suffixes[0];
            if(suffix.kind!=DeclaratorSuffixKind::Array||suffix.array_cv||suffix.array_star||suffix.array_static||
               !expected_literal(suffix.bound,"4")||b->type->kind!=TypeKind::Array||b->type->bound!=4||
               !byte_type(b->type->element)||b->type->element->cv)return false;
        }else if(b->type->kind!=TypeKind::Fundamental||b->type->fundamental!=
                 (i==3?FundamentalType::UnsignedShortInt:FundamentalType::UnsignedChar))return false;
        return true;
    }
    bool multibyte_record(const SimpleDecl& d,const Scope* owner) {
        using K=TokenKind;
        if(owner!=graph_.global||!tag_mode(owner)||mb_.alias||d.attributes||d.decomposition||
           d.specifiers.size!=2||d.declarators.size!=1||!search_word(d.specifiers[0],K::KW_TYPEDEF)||
           d.specifiers[1].kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifiers[1].class_specifier;
        if(!w||w->key!=K::KW_STRUCT||w->final||w->attributes||w->storage||w->pack||
           w->has_base_clause||!w->bases.empty()||w->members.size!=4)return false;
        const auto* c=multibyte_type(w->name);
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* slot=b&&b->name?graph_.names.find(owner,b->name):nullptr;
        if(!c||!b||!slot||slot->type!=b||slot->tag||slot->value||slot->functions||x.initializer||
           b->kind!=BindingKind::TypeAlias||b->aligned_alias||b->dependent||!b->entity||
           b->entity->kind!=EntityKind::Typedef||b->entity->name!=b->name||b->entity->owner!=owner||
           !probe_name(x.declarator,b,owner,false)||!binding_identity(b)||!same_type(b->type,c->type)||
           !same_type(b->entity->type,c->type))return false;
        uint64_t size=0,align=0;
        if(!analyzer_.object_layout(c->type,size,align)||size!=8||align!=2)return false;
        const auto* m=c->members;
        for(unsigned i=0;i<4;++i,m=m->next)if(!multibyte_field(c,m,w->members[i],i))return false;
        if(m)return false;
        mb_.record=c;
        mb_.alias=b;
        ++out_.sdk_inert_type_alias_checks;
        out_.lookup_identity_checks+=5;
        return true;
    }
    bool multibyte_finish() {
        const auto* c=mb_.record;
        if(!c)return true;
        if(!mb_.alias)return false;
        for(const auto* f:{c->default_constructor,c->copy_constructor,c->move_constructor,c->copy_assignment,
                           c->move_assignment,c->destructor})
            if(f&&(!f->implicit||!f->trivial||!alloc_quiet(f)))return false;
        for(const auto* v:analyzer_.demanded_variables())
            if(!v||!step(UINT32_MAX)||v->owner==c->scope||ClassOf(v->type)==c)return false;
        return true;
    }

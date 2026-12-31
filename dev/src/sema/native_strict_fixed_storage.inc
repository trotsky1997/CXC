// SPDX-License-Identifier: Apache-2.0
// A type-only fixed storage selection has exactly two alternatives. The
// primary projects T[N] and the sole zero-extent partial projects one byte.
// Never materialize or lay out either selector in the safety pass.
    struct FixedStorage {
        const Identifier* member=nullptr;
        const ClassEntity* zero=nullptr;
        const Type* extent=nullptr;
        struct Use {
            unsigned location;
            const Type* expected;
            const ClassEntity* dependent;
            unsigned size;
            FundamentalType element;
            unsigned repeats=0;
        };
        std::vector<Use> uses;
    };
    std::unordered_map<const ClassEntity*,FixedStorage> fixed_storages_;
    static bool fixed_byte_type(const TypeId* type) {
        return integer_keywords(type)&&type->specifiers.size==2&&
            type->specifiers[0].keyword==TokenKind::KW_UNSIGNED&&type->specifiers[1].keyword==TokenKind::KW_CHAR;
    }
    bool fixed_storage_declaration(const TemplateDecl& td,const Scope* owner) {
        const auto& spec=static_cast<const ClassDecl&>(*td.declaration).specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(!w||w->has_base_clause||w->members.size!=1||!w->members[0]||w->members[0]->kind!=DeclKind::Alias||
           td.parameters->parameters.empty()||td.parameters->parameters.size>2)return false;
        const auto& member=static_cast<const AliasDecl&>(*w->members[0]);
        const auto* c=shape_skeleton(td,owner,w);
        if(!c||member.attributes||!iterator_alias_binding(c,member.declared,member.name))return false;
        const auto* type=member.declared->type;
        const auto* f=c->templ;
        const auto* h=f->head;
        const auto* p=h->parameters;
        if(!f->pattern) {
            if(f->partials||f->partial_positions!=2||h->count!=2||type->kind!=TypeKind::Array||
               type->cv||!same_type(type->element,p[0]->type)||
               !sequence_head(td,h,owner,1,true,false,false,IndexKind::Storage))return false;
            const auto* suffix=element_suffix(member.type,p[0]->name,false);
            if(!suffix||!element_array(td,c,*suffix,type,true))return false;
            if(!fixed_storages_.emplace(c,FixedStorage{member.name,nullptr,p[1]->value_type,{}}).second)return false;
        }else {
            const auto it=fixed_storages_.find(f->pattern);
            if(it==fixed_storages_.end())return false;
            auto& storage=it->second;
            const auto& id=w->name->last();
            if(storage.zero||storage.member!=member.name||!sequence_id(id,f->pattern,2)||
               !sequence_head(td,h,owner,1,false,false,false)||!selector_written_type_arg(id.arguments[0],p[0]->name)||
               id.arguments[1].type||id.arguments[1].pack||!expected_literal(id.arguments[1].expression,"0")||
               !fixed_byte_type(member.type)||!byte_type(type)||type->cv||type->fundamental!=FundamentalType::UnsignedChar||
               !f->arguments||f->argument_count!=2||!same_type(f->arguments[0],p[0]->type)||
               !bounded_index(f->arguments[1],storage.extent)||f->arguments[1]->bound)return false;
            storage.zero=c;
        }
        if(!type_only_patterns_.insert(c).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool fixed_storage_complete() {
        for(const auto& row:fixed_storages_)
            if(!step(UINT32_MAX)||!row.second.zero||!row.second.uses.empty())return false;
        return true;
    }
    FixedStorage* fixed_storage_path(const Name* name,const Scope* from,const Scope* owner,unsigned limit) {
        if(!name||name->global||name->components.size<2||name->components.size>10||
           name->last().kind!=NameComponentKind::Identifier||name->last().template_keyword||
           name->last().has_arguments||!limit||!isolated_at(owner,limit))return nullptr;
        const unsigned depth=name->components.size-2;
        const Scope* target=depth?graph_.global:owner;
        const auto& id=name->components[depth];
        if(id.kind!=NameComponentKind::Identifier||!id.identifier)return nullptr;
        for(unsigned i=0;i<depth;++i) {
            target=direct_child_namespace(target,name->components[i]);
            if(!target||!isolated_at(target,limit))return nullptr;
        }
        if(depth) {
            auto path=*name;
            --path.components.size;
            path.typename_keyword=false;path.dependent_qualifier=false;
            if(!element_namespace(from,&path,target,depth,1,limit))return nullptr;
        }else if(!element_lookup(from,owner,id.identifier,id.location,limit))return nullptr;
        const auto* e=graph_.names.find(target,id.identifier);
        const auto* tag=e?e->type:nullptr;
        if(!tag||tag!=e->tag||e->value||!IsClassTemplate(tag)||tag->introduced_by_using||
           tag->declared_in!=target||!tag->ordinal||tag->ordinal>=limit||!tag->entity||
           tag->entity->kind!=EntityKind::Class||!sequence_id(id,tag->entity,2))return nullptr;
        const auto* primary=static_cast<const ClassEntity*>(tag->entity);
        const auto it=fixed_storages_.find(primary);
        if(it==fixed_storages_.end()||!it->second.zero||it->second.member!=name->last().identifier)return nullptr;
        return &it->second;
    }
    bool fixed_storage_projection(const TemplateDecl& td,const Scope* owner) {
        if(fixed_storages_.empty()||TemplateConstraint(td)||td.parameters->parameters.size!=2)return false;
        const auto& d=static_cast<const AliasDecl&>(*td.declaration);
        const auto* b=d.declared;
        if(!b||!d.name||b->name!=d.name||d.attributes||b->declared_in!=owner||b->kind!=BindingKind::TypeAlias||
           b->introduced_by_using||b->aligned_alias||b->invisible||!b->entity||b->entity->owner!=owner||
           b->entity->kind!=EntityKind::AliasTemplate||!same_type(b->type,b->entity->type))return false;
        const auto* entry=graph_.names.find(owner,d.name);
        if(!entry||entry->type!=b||entry->tag||entry->value)return false;
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        const auto* h=alias->head;
        if(!h||alias->discarded||h->alias_requests||!sequence_head(td,h,owner,1,true,false,false,IndexKind::Storage))return false;
        const auto* n=transform_name(d.type);
        const auto* p=h->parameters;
        auto* storage=fixed_storage_path(n,p[0]->owner,owner,h->ordinal);
        if(!storage||!n->typename_keyword||!same_type(p[1]->value_type,storage->extent))return false;
        const auto& id=n->components[n->components.size-2];
        const auto* form=sequence_qualified(b->type,storage->member);
        const auto* c=form&&form->kind==TypeKind::Class?ClassOf(form):nullptr;
        const auto* f=c?c->templ:nullptr;
        if(!f||!selector_written_type_arg(id.arguments[0],p[0]->name)||!sequence_value(id.arguments[1],p[1]->name)||
           !f->arguments||f->argument_count!=2||!same_type(f->arguments[0],p[0]->type)||
           !value_parameter_identity(f->arguments[1],p[1]))return false;
        storage->uses.push_back({id.location,b->type,c,0,FundamentalType::Int});
        ++out_.lookup_identity_checks;
        return true;
    }
    // Only observe this spelling. The existing namespace type_alias check
    // is still mandatory (including its scalar, element and length limits).
    void fixed_storage_use(const AliasDecl& d,const Scope* owner) {
        if(fixed_storages_.empty()||!d.name||d.attributes||!owner||owner->kind!=ScopeKind::Namespace)return;
        const auto* b=d.declared;
        if(!b||b->name!=d.name||b->declared_in!=owner||b->kind!=BindingKind::TypeAlias||
           b->introduced_by_using||b->aligned_alias||b->invisible||!b->entity||
           b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner||!binding_identity(b))return;
        const auto* n=transform_name(d.type);
        auto* storage=fixed_storage_path(n,owner,owner,b->ordinal);
        if(!storage||n->dependent_qualifier)return;
        const auto& id=n->components[n->components.size-2];
        const auto& arg=id.arguments[0];
        unsigned size=0;
        if(!sequence_literal(id.arguments[1],size)||size>64||arg.expression||arg.pack||!integer_keywords(arg.type))return;
        const auto& s=arg.type->specifiers;
        auto element=FundamentalType::Int;
        if(fixed_byte_type(arg.type))element=FundamentalType::UnsignedChar;
        else if(s.size==2&&s[0].keyword==TokenKind::KW_UNSIGNED&&s[1].keyword==TokenKind::KW_INT)
            element=FundamentalType::UnsignedInt;
        else if(s.size!=1||s[0].keyword!=TokenKind::KW_INT)return;
        storage->uses.push_back({id.location,b->type,nullptr,size,element});
    }
    bool fixed_storage_instance(const SpecializationKey& key,const ClassEntity* c,const ClassEntity* primary) {
        const auto* f=c?c->templ:nullptr;
        if(!f||f->pattern!=primary||f->role!=TemplateRole::Specialization||f->alias_stand_in||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->definition||
           f->definition_parameters||f->argument_count!=2||!f->arguments||!key.arguments||key.count!=2||
           !same_type(key.arguments[0],f->arguments[0])||!same_type(key.arguments[1],f->arguments[1])||
           !checked_type(c->type)||c->type->kind!=TypeKind::Class||ClassOf(c->type)!=c||
           c->owner!=primary->owner||c->name!=primary->name||
           c->layout!=FactState::NotStarted||c->members||c->bases||c->packed||c->alignment_request)return false;
        auto& storage=fixed_storages_.at(primary);
        auto& required=storage.uses;
        for(auto it=required.begin();it!=required.end();++it) {
            if(!step(f->specialization_location))return false;
            if(it->location!=f->specialization_location)continue;
            if(f->dependent_repeats!=it->repeats)return false;
            if(it->dependent) {
                if(!f->dependent||c!=it->dependent||c->complete||c->scope||f->definition_state!=FactState::NotStarted||
                   f->partial)return false;
            }else {
                const auto size=it->size;
                const auto* element=f->arguments[0];
                const auto* arg=f->arguments[1];
                if(f->dependent||!c->complete||!c->empty||!c->scope||c->scope->entity!=c||c->scope->directives||
                   f->definition_state!=FactState::Done||f->partial!=(size?nullptr:storage.zero)||
                   element->kind!=TypeKind::Fundamental||element->cv||element->fundamental!=it->element||
                   !bounded_index(arg,storage.extent)||arg->bound!=size)return false;
                const auto* entry=graph_.names.find(c->scope,storage.member);
                const auto* b=entry?entry->type:nullptr;
                if(!iterator_alias_binding(c,b,storage.member)||!same_type(b->type,it->expected))return false;
                if(size) {
                    if(!bounded_array_type(b->type)||b->type->bound!=size||!same_type(b->type->element,element))return false;
                }else if(!byte_type(b->type)||b->type->cv||b->type->fundamental!=FundamentalType::UnsignedChar)return false;
            }
            *it=required.back();
            required.pop_back();
            return true;
        }
        return false;
    }

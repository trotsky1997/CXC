// SPDX-License-Identifier: Apache-2.0
// Finite integer counterpart maps. Verify all standard signed and unsigned
// ranks plus plain char and all three cv partials. Do not merge equal sizes
// on LP64. No object, member function, or representation conversion follows.
    struct IntegerMap {
        const Identifier* member=nullptr;
        unsigned rows=0,cv=0;
        bool wrapped=false;
        uint32_t location=UINT32_MAX;
    };
    std::unordered_map<const ClassEntity*,IntegerMap> integer_maps_;
    std::unordered_map<const ClassEntity*,const Identifier*> integer_wrappers_;
    std::unordered_set<const ClassEntity*> integer_specializations_;
    const Identifier* shape_inherited_name(const ClassEntity* cls) const {
        auto underlying=enum_wrappers_.find(cls);
        if(underlying!=enum_wrappers_.end())return underlying->second;
        auto integer=integer_wrappers_.find(cls);
        return integer!=integer_wrappers_.end()?integer->second:nullptr;
    }
    bool audit_integer_maps() {
        for(const auto& [cls,map]:integer_maps_) {
            if(!step(map.location))return false;
            if(map.rows!=0x7ffu||map.cv!=0xeu||!map.wrapped) {
                unknown(map.location,"incomplete integer type mapping or qualifier propagation");return false;
            }
        }
        return true;
    }
    static unsigned unsigned_pair(const Type* from,const Type* to) {
        if(!from||!to||from->kind!=TypeKind::Fundamental||to->kind!=TypeKind::Fundamental||
           from->cv||to->cv||from->target!=target_model::Target::Linux||to->target!=from->target)return 0;
        using F=FundamentalType;
        const F s[]={F::SignedChar,F::ShortInt,F::Int,F::LongInt,F::LongLongInt};
        const F u[]={F::UnsignedChar,F::UnsignedShortInt,F::UnsignedInt,F::UnsignedLongInt,F::UnsignedLongLongInt};
        for(unsigned i=0;i<5;++i) {
            if(to->fundamental!=u[i])continue;
            if(from->fundamental==s[i])return 1u<<i;
            if(from->fundamental==u[i])return 1u<<(5+i);
        }
        return from->fundamental==F::Char&&to->fundamental==F::UnsignedChar?1u<<10:0;
    }
    static bool integer_keywords(const TypeId* x) {
        if(!x||x->specifiers.empty()||x->specifiers.size>4||!selector_empty_declarator(x->declarator))return false;
        for(const auto& s:x->specifiers) {
            if(s.kind!=DeclSpecKind::Keyword)return false;
            switch(s.keyword) {
            case TokenKind::KW_SIGNED:case TokenKind::KW_UNSIGNED:case TokenKind::KW_SHORT:
            case TokenKind::KW_LONG:case TokenKind::KW_CHAR:case TokenKind::KW_INT:break;
            default:return false;
            }
        }
        return true;
    }
    bool integer_primary(const TemplateDecl& t,const Scope* owner,const DeclSpecifier& spec) {
        const auto* n=spec.name;
        if(spec.keyword!=TokenKind::KW_STRUCT||!plain_name(n)||n->qualified()||t.parameters->parameters.size!=1)return false;
        const auto* entry=graph_.names.find(owner,n->last().identifier);
        const auto* tag=entry?entry->tag:nullptr;
        const auto* cls=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;const auto* h=f?f->head:nullptr;
        if(!h||!t.parameters->parameters[0]||tag->introduced_by_using||tag->declared_in!=owner||cls->owner!=owner||cls->name!=n->last().identifier||
           cls->scope||cls->complete||cls->members||cls->bases||cls->key!=TokenKind::KW_STRUCT||
           f->role!=TemplateRole::Template||f->pattern||f->definition||f->definition_parameters||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !f->partials||f->partial_positions||!same_type(tag->type,cls->type)||!h->parameters||h->count!=1||
           !h->parameters[0]||!shape_pattern_head(t,h,h->parameters[0]->owner,owner,owner))return false;
        if(!integer_maps_.emplace(cls,IntegerMap{nullptr,0,0,false,t.location}).second||!type_only_patterns_.insert(cls).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool integer_row(const ClassEntity* primary,const ClassSpecifier* w,const AliasDecl& a,IntegerMap& map) {
        const auto* b=a.declared;
        const auto* scope=b?b->declared_in:nullptr;
        const auto* c=scope&&scope->kind==ScopeKind::Class&&scope->entity&&scope->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(scope->entity):nullptr;
        const auto* f=c?c->templ:nullptr;
        const auto& arg=w->name->last().arguments[0];
        if(!f||c->scope!=scope||c->owner!=primary->owner||c->name!=primary->name||scope->directives||
           !c->complete||!c->empty||c->members||c->member_count||c->bases||c->base_count||c->dependent_bases||
           c->dynamic||c->polymorphic||c->user_declared_constructor||c->inherits_constructors||
           c->has_conversion_functions||c->alignment_request||c->pack||c->packed||c->may_alias||
           !c->type||ClassOf(c->type)!=c||!checked_type(c->type)||c->layout!=FactState::NotStarted||
           f->role!=TemplateRole::Specialization||!f->explicit_specialization||f->dependent||f->pattern!=primary||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->head||f->partial||
           f->argument_count!=1||!f->arguments||arg.pack||arg.expression||!integer_keywords(arg.type)||
           !iterator_alias_binding(c,b,a.name)||!integer_keywords(a.type)||!checked_type(f->arguments[0]))return false;
        const unsigned bit=unsigned_pair(f->arguments[0],b->type);
        if(!bit||(map.rows&bit)||analyzer_.existing_unary_class_specialization(primary,f->arguments[0])!=c||
           !integer_specializations_.insert(c).second||!type_only_patterns_.insert(c).second)return false;
        map.member=a.name;map.rows|=bit;
        ++out_.lookup_identity_checks;
        return true;
    }
    static const Name* qualified_member_name(const TypeId* x,unsigned cv) {
        if(!x||!selector_empty_declarator(x->declarator)||x->specifiers.size<2||x->specifiers.size>3)return nullptr;
        unsigned seen=0;
        for(uint32_t i=0;i+1<x->specifiers.size;++i) {
            const auto& s=x->specifiers[i];
            if(s.kind!=DeclSpecKind::Keyword)return nullptr;
            unsigned bit=s.keyword==TokenKind::KW_CONST?kConst:s.keyword==TokenKind::KW_VOLATILE?kVolatile:0;
            if(!bit||(bit&seen))return nullptr;
            seen|=bit;
        }
        const auto& final=x->specifiers[x->specifiers.size-1];
        return cv==seen&&final.kind==DeclSpecKind::Name?final.name:nullptr;
    }
    bool integer_qualified(const TemplateDecl& t,const ClassEntity* primary,const ClassSpecifier* w,
                           const AliasDecl& a,IntegerMap& map) {
        const auto* cls=shape_skeleton(t,primary->owner,w);
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->pattern!=primary||!map.member||!shape_pattern_head(t,f->head,f->definition_parameters,
           primary->owner,primary->owner)||!iterator_alias_binding(cls,a.declared,a.name)||
           f->argument_count!=1||!f->arguments||!f->arguments[0])return false;
        const auto* p=f->head->parameters[0];
        const auto& arg=w->name->last().arguments[0];
        const unsigned cv=f->arguments[0]->cv;
        if(!cv||cv>(kConst|kVolatile)||(map.cv&(1u<<cv))||arg.pack||arg.expression||
           !same_type(f->arguments[0]->unqualified,p->type)||!expected_param_name(qualified_member_name(arg.type,cv),p->name))
            return false;
        const auto* n=qualified_member_name(a.type,cv);
        if(!n||n->global||!n->typename_keyword||n->components.size!=2)return false;
        const auto& first=n->components[0];const auto& last=n->last();
        if(first.kind!=NameComponentKind::Identifier||first.identifier!=primary->name||first.template_keyword||
           !first.has_arguments||first.arguments.size!=1||!selector_written_type_arg(first.arguments[0],p->name)||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments||
           last.identifier!=a.name)return false;
        const auto* result=a.declared->type;
        if(!result||result->kind!=TypeKind::TemplateParameter||result->cv!=cv||
           !result->entity||result->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* member=static_cast<const TemplateParameterEntity*>(result->entity);
        const auto* q=member->qualifier;
        const auto* c=q&&!q->cv?ClassOf(q):nullptr;
        const auto* instance=c?c->templ:nullptr;
        if(!instance||!instance->dependent||instance->pattern!=primary||instance->argument_count!=1||
           !instance->arguments||!same_type(instance->arguments[0],p->type)||!same_type(c->type,q)||
           member->non_type||member->pack||member->template_template||member->name!=a.name||
           !member->canonical||!same_type(member->canonical->qualifier,q)||!type_only_patterns_.insert(cls).second)return false;
        shape_delegates_.insert(c);
        map.cv|=1u<<cv;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool integer_wrapper(const TemplateDecl& t,const Scope* owner,const ClassSpecifier* w) {
        if(!w->members.empty()||!w->has_base_clause||w->bases.size!=1||w->name->last().has_arguments)return false;
        const auto& wb=w->bases[0];
        const auto* n=wb.name;
        if(wb.is_virtual||wb.virtual_first||wb.pack||!wb.dependent||(wb.has_access&&wb.access!=TokenKind::KW_PUBLIC)||
           !n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=2)return false;
        const auto& ns=n->components[0];const auto& last=n->last();
        if(ns.kind!=NameComponentKind::Identifier||ns.template_keyword||ns.has_arguments||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||!last.has_arguments||last.arguments.size!=1)return false;
        const auto* ty=graph_.logical_or_bases.find(&wb);
        const auto* c=ty&&!ty->cv?ClassOf(ty):nullptr;
        const auto* f=c?c->templ:nullptr;
        const auto it=integer_maps_.find(f?f->pattern:nullptr);
        if(it==integer_maps_.end()||!it->second.member||f->argument_count!=1||!f->arguments||!f->dependent||
           !same_type(c->type,ty)||f->pattern->name!=last.identifier)return false;
        const auto* sub=f->pattern->owner;
        const auto* e=graph_.names.find(owner,ns.identifier);
        const auto* b=e?e->type:nullptr;
        if(!b||b->kind!=BindingKind::Namespace||b->introduced_by_using||b->entity!=sub->entity||
           b->declared_in!=owner||sub->parent!=owner)return false;
        const auto* wrapper=shape_skeleton(t,owner,w);
        if(!wrapper||wrapper->templ->partials||wrapper->templ->partial_positions||
           !shape_pattern_head(t,wrapper->templ->head,wrapper->templ->definition_parameters,owner,owner))return false;
        const auto* p=wrapper->templ->head->parameters[0];
        if(!selector_written_type_arg(last.arguments[0],p->name)||!same_type(p->type,f->arguments[0])||
           !integer_wrappers_.emplace(wrapper,it->second.member).second||!type_only_patterns_.insert(wrapper).second)return false;
        shape_delegates_.insert(c);
        it->second.wrapped=true;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool unsigned_mapping(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||t.kind!=DeclKind::Template||!t.declaration||!t.parameters||
           TemplateConstraint(t)||t.declaration->kind!=DeclKind::Class||t.parameters->parameters.size>1)return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        if(spec.kind==DeclSpecKind::Elaborated)return integer_primary(t,owner,spec);
        if(integer_maps_.empty()||spec.kind!=DeclSpecKind::Class||!spec.class_specifier)return false;
        const auto* w=spec.class_specifier;
        const auto* n=w->name;
        if(!n||n->global||n->dependent_qualifier||n->components.size!=1||n->last().kind!=NameComponentKind::Identifier||
           n->last().template_keyword||w->key!=TokenKind::KW_STRUCT||w->final||w->pack||w->attributes)return false;
        if(!w->bases.empty())return t.parameters->parameters.size==1&&integer_wrapper(t,owner,w);
        if(w->has_base_clause||!n->last().has_arguments||n->last().arguments.size!=1||w->members.size!=1||
           !w->members[0]||w->members[0]->kind!=DeclKind::Alias||!step(w->members[0]->location))return false;
        const auto& a=static_cast<const AliasDecl&>(*w->members[0]);
        const auto* entry=graph_.names.find(owner,n->last().identifier);
        const auto* tag=entry?entry->tag:nullptr;
        const auto* primary=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        auto it=integer_maps_.find(primary);
        if(it==integer_maps_.end()||primary->owner!=owner||tag->declared_in!=owner||tag->introduced_by_using||
           !a.name||a.attributes||(it->second.member&&a.name!=it->second.member))return false;
        return t.parameters->parameters.empty()?integer_row(primary,w,a,it->second):
            integer_qualified(t,primary,w,a,it->second);
    }

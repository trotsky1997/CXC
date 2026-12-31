// SPDX-License-Identifier: Apache-2.0
// Declaration-only element selection: strip references, decay arrays and
// functions, otherwise remove cv and unwrap a borrowed value. Record the
// single permitted dependent formation of each step, never a layout.
    enum class ElementRole { Wrapper, Unwrap, Decay };
    struct ElementStep {
        ElementRole role;
        const Identifier* member=nullptr;
        const ClassEntity* formation=nullptr;
        unsigned projections=0;
        const ClassEntity* remove_ref=nullptr;
        const ClassEntity* alternate=nullptr;
    };
    std::unordered_map<const ClassEntity*,ElementStep> element_steps_;
    std::unordered_map<const AliasTemplateEntity*,const ClassEntity*> element_aliases_;
    bool element_instance(const SpecializationKey& key,const Entity* entity) {
        if(key.primary==callable_.reference)return true;
        if(element_steps_.empty()||key.primary->kind!=EntityKind::Class)return true;
        const auto it=element_steps_.find(static_cast<const ClassEntity*>(key.primary));
        if(it==element_steps_.end())return true;
        const auto* form=entity==it->second.alternate?it->second.alternate:it->second.formation;
        return form&&form==entity&&key.count==1&&key.arguments==form->templ->arguments&&
            form->templ->pattern==key.primary&&!form->templ->dependent_repeats;
    }
    bool complete_elements() {
        for(const auto& [alias,decay]:element_aliases_) {
            if(!step(UINT32_MAX)||!element_steps_.contains(decay)||
               alias->head->alias_requests!=(element_steps_.at(decay).alternate?2u:0u))return false;
        }
        for(const auto& row:element_steps_) {
            const auto& state=row.second;
            if(!step(UINT32_MAX)||!state.formation||(state.role==ElementRole::Decay&&state.projections!=15))return false;
        }
        return true;
    }
    bool element_forward(const TemplateDecl& t,const Scope* owner,const DeclSpecifier& spec) {
        const auto* n=spec.name;
        if(spec.keyword!=TokenKind::KW_CLASS||!plain_name(n)||n->qualified())return false;
        const auto* e=graph_.names.find(owner,n->last().identifier);
        const auto* b=e?e->tag:nullptr;
        if(!b||e->type!=b||e->value||!IsClassTemplate(b)||b->hidden||b->invisible||b->introduced_by_using||
           b->declared_in!=owner||!b->entity||b->entity->kind!=EntityKind::Class)return false;
        const auto* cls=static_cast<const ClassEntity*>(b->entity);
        const auto* f=cls->templ;
        const auto* h=f?f->head:nullptr;
        if(!h||h->count!=1||!h->parameters||!h->parameters[0]||
           !probe_head(t,h,h->parameters[0]->owner,owner)||cls->owner!=owner||cls->key!=TokenKind::KW_CLASS||
           cls->name!=b->name||cls->layout!=FactState::NotStarted||
           f->role!=TemplateRole::Template||f->partials||f->partial_positions||f->pattern||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !same_type(b->type,cls->type)||!analyzer_.existing_unary_class_specialization(cls,h->parameters[0]->type))
            return false;
        // A wrapper admits a single dependent key and no concrete one.
        // Leave an opaque policy with two concrete character requests for
        // exact alias reconciliation, including earlier explicit aliases.
        if(!f->definition&&NativeStrictTemplateAudit::paired_characters(analyzer_,cls))return false;
        // The graph already contains later definitions. A forward witness
        // may form the exact dependent argument, never authorize completion.
        // Retain the independently checked declaration-only obligation:
        // its pending definition and any extra demand still fail closed.
        if(cls!=callable_.reference&&(f->definition||f->definition_parameters||cls->complete||cls->scope)&&
           !forwards_.declaration(t,owner))return false;
        return element_steps_.emplace(cls,ElementStep{ElementRole::Wrapper}).second;
    }
    const Type* element_formation(const Type* type,const NameComponent& id,ElementRole role) {
        if(!type||type->cv||type->kind!=TypeKind::Class||id.kind!=NameComponentKind::Identifier||
           !id.has_arguments||id.template_keyword||id.arguments.size!=1||id.arguments[0].pack)return nullptr;
        const auto* c=ClassOf(type);
        const auto* f=c?c->templ:nullptr;
        if(!f||!f->pattern||f->pattern->name!=id.identifier||f->role!=TemplateRole::Specialization||
           !f->dependent||f->argument_count!=1||!f->arguments||!checked_type(f->arguments[0])||
           (f->specialization_location!=id.location&&
            !(role==ElementRole::Wrapper&&c==callable_.results[0]))||
           f->partial||f->definition||f->definition_parameters||
           f->definition_state!=FactState::NotStarted||f->alias_stand_in||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||c->complete||c->scope||
           c->layout!=FactState::NotStarted||!same_type(c->type,type))return nullptr;
        auto it=element_steps_.find(f->pattern);
        if(it==element_steps_.end()||it->second.role!=role||it->second.formation)return nullptr;
        return f->arguments[0];
    }
    const ClassEntity* element_transform(const TemplateArgument& arg,const Scope* owner,
                                         const TemplateParameterEntity* p,const Type* actual) {
        if(!arg.type||arg.expression||arg.pack||!owner->parent||owner->directives)return nullptr;
        const auto* n=transform_name(arg.type);
        const auto* cls=transform_named_alias(n,owner->parent);
        if(!cls||graph_.names.find(owner,n->last().identifier)||graph_.names.find(p->owner,n->last().identifier)||
           !selector_written_type_arg(n->last().arguments[0],p->name)||
           !same_type(transform_argument(actual,cls,transform_member(cls)),p->type))return nullptr;
        return cls;
    }
    bool element_alias(const TemplateDecl& t,const Scope* owner,const AliasDecl& a) {
        const auto* b=a.declared;
        if(a.attributes||!a.name||!b||b->name!=a.name||b->kind!=BindingKind::TypeAlias||b->aligned_alias||
           b->declared_in!=owner||b->introduced_by_using||!b->entity||b->entity->kind!=EntityKind::AliasTemplate||
           b->entity->owner!=owner||!same_type(b->type,b->entity->type))return false;
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        const auto* h=alias->head;
        const auto* entry=graph_.names.find(owner,a.name);
        if(alias->discarded||!h||h->count!=1||!h->parameters||!h->parameters[0]||!entry||entry->type!=b||
           !probe_head(t,h,h->parameters[0]->owner,owner))return false;
        const auto* n=transform_name(a.type);
        if(!n||n->global||!n->typename_keyword||n->components.size!=2||
           n->last().kind!=NameComponentKind::Identifier||n->last().has_arguments||n->last().template_keyword||
           b->type->kind!=TypeKind::TemplateParameter||!b->type->entity||
           b->type->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* member=static_cast<const TemplateParameterEntity*>(b->type->entity);
        const auto* input=element_formation(member->qualifier,n->components[0],ElementRole::Decay);
        if(!input)return false;
        const auto* cls=ClassOf(member->qualifier)->templ->pattern;
        auto it=element_steps_.find(cls);
        if(cls->owner!=owner||it==element_steps_.end()||it->second.member!=n->last().identifier||
           !same_type(dependent_member_argument(b->type,cls,it->second.member),input))return false;
        const auto* transform=element_transform(n->components[0].arguments[0],owner,h->parameters[0],input);
        if(!transform_mask(transform,transform_lref|transform_rref))return false;
        it->second.formation=ClassOf(member->qualifier);
        it->second.remove_ref=transform;
        return element_aliases_.emplace(alias,cls).second;
    }
    bool element_base(const TemplateDecl& t,const ClassSpecifier& w,const ClassEntity* cls) {
        const auto* f=cls->templ;
        if(!probe_head(t,f->head,f->definition_parameters,cls->owner)||!w.members.empty()||
           !w.has_base_clause||w.bases.size!=1||!f->partials||f->partial_positions)return false;
        const auto& wb=w.bases[0];
        const auto* n=wb.name;
        if(wb.is_virtual||wb.virtual_first||wb.pack||wb.has_access||!n||n->global||n->typename_keyword||
           n->dependent_qualifier||n->components.size!=1)return false;
        const auto* base=graph_.logical_or_base_type(&wb);
        const auto* arg=element_formation(base,n->last(),ElementRole::Unwrap);
        if(!arg)return false;
        const auto* source=ClassOf(base)->templ->pattern;
        const auto it=element_steps_.find(source);
        if(source->owner!=cls->owner||it==element_steps_.end())return false;
        const auto* cv=element_transform(n->last().arguments[0],cls->owner,f->head->parameters[0],arg);
        const auto transform=cv_compositions_.find(cv);
        if(transform==cv_compositions_.end()||transform->second.ref_first||element_steps_.contains(cls))return false;
        it->second.formation=ClassOf(base);
        return element_steps_.emplace(cls,ElementStep{ElementRole::Decay,it->second.member}).second;
    }
    bool element_unwrap(const TemplateDecl& t,const ClassEntity* cls,const AliasDecl& a,
                        const TypeId* written,const Type* actual) {
        const auto* f=cls->templ;
        const auto* primary=f->pattern;
        const auto* n=transform_name(written);
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !type_only_patterns_.contains(primary)||!probe_head(t,f->head,f->definition_parameters,cls->owner)||
           !primary->templ->partial_positions||primary->templ->partials||
           !transform_mask(primary,0)||a.name!=transform_member(primary))return false;
        const auto* p=f->head->parameters[0];
        const auto* arg=element_formation(actual,n->last(),ElementRole::Wrapper);
        if(!arg||ClassOf(actual)->templ->pattern->owner!=cls->owner->parent||
           !selector_written_type_arg(n->last().arguments[0],p->name)||!same_type(arg,p->type)||
           !iterator_wrapper(a.type,a.declared->type,p,false))return false;
        auto old=simple_transforms_.find(primary);
        if(old==simple_transforms_.end()||element_steps_.contains(primary))return false;
        old->second.other=true;
        element_steps_.find(ClassOf(actual)->templ->pattern)->second.formation=ClassOf(actual);
        return element_steps_.emplace(primary,ElementStep{ElementRole::Unwrap,a.name}).second;
    }
    static const DeclaratorSuffix* element_suffix(const TypeId* id,const Identifier* param,bool pointer) {
        if(!id||id->specifiers.size!=1||id->specifiers[0].kind!=DeclSpecKind::Name||
           !expected_param_name(id->specifiers[0].name,param))return nullptr;
        const auto* d=id->declarator;
        if(!d||!d->abstract||d->name||d->attributes||d->pack!=PackPosition::None||
           d->c_prototype_star||d->c_nested_type_attributes||!d->pointers.empty()||d->suffixes.size!=1||
           (pointer?!cast_reference_declarator(d->nested,TokenKind::OP_STAR,true,false):d->nested!=nullptr))
            return nullptr;
        return &d->suffixes[0];
    }
    bool element_array(const TemplateDecl& t,const ClassEntity* c,const DeclaratorSuffix& suffix,const Type* type,
                       bool member=false) {
        const auto* h=c->templ->head;
        if(suffix.kind!=DeclaratorSuffixKind::Array||suffix.array_cv||suffix.array_static||suffix.array_star||
           type->runtime_array()||type->has_array_bound()||type->c_variably_modified||h->trailing_pack!=h->count)
            return false;
        if(!suffix.bound)return !type->owner&&h->count==1;
        if(h->count!=2||!type->owner||type->owner->kind!=TypeKind::TemplateParameter||
           !type->owner->entity||type->owner->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* wp=t.parameters->parameters[1];
        const auto* p=h->parameters[1];
        if(!p->non_type||!p->canonical||p->pack||p->template_template||p->index!=1||
           !wide_unsigned(p->value_type)||p->value_type->cv||!checked_type(p->value_type)||
           !p->name||nttp_name(wp)!=p->name||wp->pack||wp->specifiers.size!=1||
           wp->specifiers[0].kind!=DeclSpecKind::Name||!unqualified_id(suffix.bound,p->name))return false;
        const auto* placeholder=static_cast<const TemplateParameterEntity*>(type->owner->entity);
        const auto* e=graph_.names.find(p->owner,p->name);
        const auto* b=e?e->value:nullptr;
        return b&&b->entity==p&&b->declared_in==p->owner&&b->kind==BindingKind::TemplateValue&&
            same_type(b->type,p->value_type)&&placeholder->named==p->canonical&&
            placeholder->expression==suffix.bound&&placeholder->expression_scope==(member?c->scope:p->owner)&&
            (!member||element_lookup(c->scope,p->owner,p->name,t.location));
    }
    static bool element_function_syntax(const DeclaratorSuffix& suffix,const Identifier* pack,bool nt) {
        const auto* params=suffix.parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||!params||params->has_defaults||params->ellipsis||
           params->parameters.size!=1||suffix.qualifiers.size!=unsigned(nt))return false;
        if(nt&&(suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].noexcept_operand))
            return false;
        const auto* p=params->parameters[0];
        if(!p||p->explicit_object||p->default_argument)return false;
        const auto* d=p->declarator;
        return p->specifiers.size==1&&p->specifiers[0].kind==DeclSpecKind::Name&&
            expected_param_name(p->specifiers[0].name,pack)&&d&&d->pack==PackPosition::BeforeName&&
            !d->abstract&&!d->nested&&!d->name&&!d->attributes&&d->pointers.empty()&&d->suffixes.empty();
    }
    bool element_function(const TemplateDecl& t,const ClassEntity* c,const DeclaratorSuffix& suffix,
                          const AliasDecl& a,const Type* fn) {
        const auto* h=c->templ->head;
        if(h->count!=2||h->trailing_pack!=1||!shape_named_pack(t,h,c->templ->definition_parameters,1)||
           fn->function_cv||fn->ref!=RefQualifier::None||fn->variadic||fn->param_count!=1||!fn->params||
           !checked_type(fn->params[0])||fn->params[0]->kind!=TypeKind::Expansion||
           !same_type(fn->params[0]->element,h->parameters[1]->type))return false;
        const auto* nt=fn->owner;
        if(nt&&(nt->kind!=TypeKind::Value||nt->entity||nt->bound!=1||!scalar(nt->element)||
                nt->element->fundamental!=FundamentalType::Bool))return false;
        const auto* result=element_suffix(a.type,h->parameters[0]->name,true);
        const auto* pack=h->parameters[1]->name;
        return result&&element_function_syntax(suffix,pack,nt!=nullptr)&&
            element_function_syntax(*result,pack,nt!=nullptr)&&same_type(a.declared->type->element,fn);
    }
    bool element_partial(const TemplateDecl& t,const ClassSpecifier& w,const ClassEntity* c) {
        const auto* f=c->templ;
        const auto& args=w.name->last().arguments;
        if(w.has_base_clause||!w.bases.empty()||w.members.size!=1||!w.members[0]||
           w.members[0]->kind!=DeclKind::Alias||args.size!=1||args[0].pack||!args[0].type||args[0].expression||
           f->argument_count!=1||!f->arguments||!checked_type(f->arguments[0])||f->arguments[0]->cv)return false;
        const auto& a=static_cast<const AliasDecl&>(*w.members[0]);
        const auto* b=a.declared;
        const auto* e=a.name?graph_.names.find(c->scope,a.name):nullptr;
        if(a.attributes||!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||
           b->entity->kind!=EntityKind::Typedef||b->declared_in!=c->scope||b->entity->owner!=c->scope||
           !same_type(b->type,b->entity->type)||!e||e->type!=b)return false;
        const auto* type=f->arguments[0];
        if(type->kind==TypeKind::Class)return element_unwrap(t,c,a,args[0].type,type);
        auto it=element_steps_.find(f->pattern);
        if(it==element_steps_.end()||it->second.role!=ElementRole::Decay||a.name!=it->second.member||
           b->type->kind!=TypeKind::Pointer||b->type->cv||!f->head->count||f->head->count>2)return false;
        const auto* p=f->head->parameters[0];
        if(!selector_type_head(t.parameters->parameters[0],p,f->definition_parameters,0,false,nullptr,nullptr)||
           !same_type(type->element,p->type))return false;
        const auto* suffix=element_suffix(args[0].type,p->name,false);
        if(!suffix)return false;
        unsigned bit=0;
        if(type->kind==TypeKind::Array) {
            if(!element_array(t,c,*suffix,type)||!iterator_wrapper(a.type,b->type,p,true))return false;
            bit=type->owner?1u:2u;
        }else if(type->kind==TypeKind::Function) {
            if(!element_function(t,c,*suffix,a,type))return false;
            bit=type->owner?4u:8u;
        }
        if(!bit||(it->second.projections&bit))return false;
        it->second.projections|=bit;
        return true;
    }
    bool element_declaration(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||t.kind!=DeclKind::Template||TemplateConstraint(t)||
           !t.declaration||!t.parameters||t.parameters->parameters.empty()||t.parameters->parameters.size>2)return false;
        if(t.declaration->kind==DeclKind::Alias)
            return !element_steps_.empty()&&element_alias(t,owner,static_cast<const AliasDecl&>(*t.declaration));
        if(t.declaration->kind!=DeclKind::Class)return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        if(spec.kind==DeclSpecKind::Elaborated)return element_forward(t,owner,spec);
        if(element_steps_.empty()||spec.kind!=DeclSpecKind::Class||!spec.class_specifier)return false;
        const auto& w=*spec.class_specifier;
        if(!w.name||w.name->components.empty()||(!w.name->last().has_arguments&&!w.has_base_clause))return false;
        if(w.name->last().has_arguments) {
            if(w.members.size!=1||!w.members[0]||w.members[0]->kind!=DeclKind::Alias)return false;
        }else if(!w.members.empty()||w.bases.size!=1)return false;
        const auto* cls=shape_skeleton(t,owner,&w);
        if(!cls||!(cls->templ->pattern?element_partial(t,w,cls):element_base(t,w,cls)))return false;
        if(!type_only_patterns_.insert(cls).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }
// A factory may write a functional cast to the checked record using
// two actual projections. Its body has no instantiation or object code.
    bool element_namespace(const Scope* lexical,const Name* n,const Scope* target,uint32_t count,uint32_t tail=1,uint32_t limit=0) {
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier!=(tail==2)||n->components.size!=count+tail)return false;
        const auto* owner=target;
        for(unsigned i=count;i-->0;) {
            const auto& id=n->components[i];
            if(!step(id.location)||!owner||!owner->parent||owner->kind!=ScopeKind::Namespace||
               !owner->entity||owner->entity->kind!=EntityKind::Namespace||
               id.kind!=NameComponentKind::Identifier||id.has_arguments||id.template_keyword||
               owner->entity->name!=id.identifier)return false;
            const auto* e=graph_.names.find(owner->parent,id.identifier);
            const auto* b=e?e->type:nullptr;
            if(!b||e->value||b->kind!=BindingKind::Namespace||b->entity!=owner->entity||b->introduced_by_using||
               b->declared_in!=owner->parent||(limit&&(!b->ordinal||b->ordinal>limit))||
               static_cast<const NamespaceEntity*>(b->entity)->scope!=owner)return false;
            owner=owner->parent;
        }
        return owner==graph_.global&&element_lookup(lexical,owner,n->components[0].identifier,n->location,limit);
    }
    bool element_lookup(const Scope* from,const Scope* to,const Identifier* id,uint32_t loc,uint32_t limit=0) {
        for(auto* s=from;s!=to;s=s->parent)
            if(!isolated_at(s,limit)||!step(loc)||graph_.names.find(s,id))return false;
        return true;
    }
    const ClassEntity* factory_result(const Name* n,const FunctionEntity* f) {
        if(!n||n->typename_keyword||n->global||n->dependent_qualifier||n->components.size!=1)return nullptr;
        const auto& id=n->last();
        if(id.kind!=NameComponentKind::Identifier||id.template_keyword||!id.has_arguments||id.arguments.size!=2||
           !element_lookup(f->scope,f->owner,id.identifier,n->location))return nullptr;
        const auto* e=graph_.names.find(f->owner,id.identifier);
        const auto* tag=e?e->tag:nullptr;
        if(!tag||tag!=e->type||e->value||!IsClassTemplate(tag)||!tag->introduced_by_using||
           tag->declared_in!=f->owner||!tag->entity||tag->entity->kind!=EntityKind::Class)return nullptr;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        return inert_class_templates_.contains(c)&&c->templ->definition->members.size==15&&
            c->name==id.identifier&&same_type(c->type,tag->type)?c:nullptr;
    }
    const Identifier* factory_argument(const Expr* e,const FunctionEntity* factory,const Scope* origin,
                                       const Identifier* type,const Identifier* parameter) {
        if(!e||e->facts||e->adl_only||e->kind!=ExprKind::Call)return nullptr;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* fn=call.callee;
        if(!fn||fn->facts||fn->adl_only||fn->kind!=ExprKind::Id||call.arguments.size!=1||
           !call.arguments[0]||call.arguments[0]->kind!=ExprKind::Id||call.arguments[0]->facts||
           !unqualified_id(call.arguments[0],parameter))return nullptr;
        const auto* n=expected_id(fn);
        if(!element_namespace(factory->scope,n,factory->owner,1,1,factory->definition_ordinal))return nullptr;
        const auto& id=n->last();
        if(id.kind!=NameComponentKind::Identifier||id.template_keyword||!id.has_arguments||
           id.arguments.size!=1||!selector_written_type_arg(id.arguments[0],type))return nullptr;
        const auto* entry=graph_.names.find(factory->owner,id.identifier);
        unsigned seen=0;
        const ClassEntity* transform=nullptr;
        for(const auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            const auto* b=node->binding;
            const auto* f=function(b);
            auto wired=inert_functions_.find(f);
            if(!step(n->location)||!b||!b->introduced_by_using||b->declared_in!=factory->owner||
               !f||f->owner!=origin||f->name!=id.identifier||!same_type(b->type,f->type)||
               wired==inert_functions_.end()||wired->second.role!=InertRole::Forward||
               (transform&&transform!=wired->second.transform))return nullptr;
            transform=wired->second.transform;
            const auto bit=f->type->params[0]->kind==TypeKind::LValueReference?1u:2u;
            if(seen&bit)return nullptr;
            seen|=bit;
        }
        return seen==3?id.identifier:nullptr;
    }
    const AliasTemplateEntity* factory_projection(const TemplateArgument& arg,const FunctionEntity* f,
                                                  const Scope* origin,const TemplateParameterEntity* p) {
        const auto* n=arg.type?transform_name(arg.type):nullptr;
        if(arg.expression||arg.pack||!n||n->components.size!=4||n->components[2].kind!=NameComponentKind::Identifier)
            return nullptr;
        const auto* e=graph_.names.find(origin,n->components[2].identifier);
        const auto* ns=e?e->type:nullptr;
        if(!ns||ns->kind!=BindingKind::Namespace||!ns->entity||ns->entity->kind!=EntityKind::Namespace)return nullptr;
        const auto* scope=static_cast<const NamespaceEntity*>(ns->entity)->scope;
        if(!element_namespace(f->scope,n,scope,3,1,f->definition_ordinal)||scope->parent!=origin)return nullptr;
        const auto& id=n->last();
        if(id.kind!=NameComponentKind::Identifier||id.template_keyword||!id.has_arguments||
           id.arguments.size!=1||!selector_written_type_arg(id.arguments[0],p->name))return nullptr;
        const auto* entry=graph_.names.find(scope,id.identifier);
        const auto* b=entry?entry->type:nullptr;
        if(!b||!b->entity||entry->value||b->introduced_by_using||b->declared_in!=scope||
           b->entity->kind!=EntityKind::AliasTemplate)return nullptr;
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        return element_aliases_.contains(alias)?alias:nullptr;
    }
    bool checked_factory(const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h) {
        const auto* type=f->type;
        const auto* fn=d.declarator;
        const auto* params=f->parameters;
        const auto* block=f->scope->children;
        if(h->count!=2||f->default_arguments||d.attributes||d.specifiers.size!=2||
           d.specifiers[0].kind!=DeclSpecKind::Keyword||d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||
           d.specifiers[1].kind!=DeclSpecKind::Keyword||d.specifiers[1].keyword!=TokenKind::KW_AUTO||
           !probe_name(fn,d.declared,f->owner,true)||fn->suffixes[0].kind!=DeclaratorSuffixKind::Function||
           !fn->suffixes[0].qualifiers.empty()||fn->suffixes[0].parameters!=params||
           !params||params->ellipsis||params->has_defaults||params->parameters.size!=2||
           !same_type(type,f->signature)||type->kind!=TypeKind::Function||type->cv||type->function_cv||type->variadic||
           type->element!=analyzer_.auto_placeholder()||type->param_count!=2||!type->params||
           !block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->bindings||block->children||
           block->next_sibling||f->body!=&d.body||d.body.try_block||d.body.reserved_call||d.body.ctor_initializer||
           !d.body.body||d.body.body->function_body_syntax!=kOrdinaryReturn||d.body.body->items.size!=1)return false;
        const auto* e=inert_return(d.body.body->items[0]);
        if(!e||e->facts||e->kind!=ExprKind::FunctionalCast)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
        if(cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name||cast.compound_type||
           cast.compound_storage||cast.aggregate||cast.braced||cast.arguments.size!=2)return false;
        const auto* n=cast.type[0].name;
        const auto* result=factory_result(n,f);
        if(!result)return false;
        const AliasTemplateEntity* alias=nullptr;
        const Identifier* helper=nullptr;
        const Type* args[2]={};
        const auto* binding=f->scope->bindings;
        for(unsigned i=0;i<2;++i) {
            const auto* p=h->parameters[i];
            const auto* x=params->parameters[i];
            const auto* t=type->params[i];
            if(!x||x->default_argument||x->explicit_object||x->specifiers.size!=1||
               x->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(x->specifiers[0].name,p->name)||
               !cast_reference_declarator(x->declarator,TokenKind::OP_LAND,false,false)||
               !checked_type(t)||t->kind!=TypeKind::RValueReference||t->cv||!same_type(t->element,p->type))return false;
            const auto* id=x->declarator->name->last().identifier;
            if(!exchange_parameter(f->scope,binding,id,t)||!binding->dependent)return false;
            const auto* call=factory_argument(cast.arguments[i],f,result->owner,p->name,id);
            const auto* projection=factory_projection(n->last().arguments[i],f,result->owner,p);
            if(!call||!projection||(i&&(projection!=alias||call!=helper)))return false;
            alias=projection;helper=call;
            args[i]=NativeStrictTemplateAudit::existing_alias(analyzer_,alias,p->type);
            if(!checked_type(args[i])||args[i]->kind!=TypeKind::TemplateParameter)return false;
            binding=binding->next;
        }
        if(binding||!same_type(args[0],alias->type))return false;
        const auto* form=analyzer_.existing_binary_class_specialization(result,args[0],args[1]);
        if(!record_form_identity(result,form,false)||form->templ->specialization_location!=n->last().location||
           !same_type(form->templ->arguments[0],args[0])||!same_type(form->templ->arguments[1],args[1]))return false;
        auto found=element_aliases_.find(alias);
        if(found==element_aliases_.end())return false;
        auto it=element_steps_.find(found->second);
        if(it==element_steps_.end())return false;
        auto& state=it->second;
        const auto* input=dependent_member_argument(args[1],found->second,state.member);
        const auto* member=static_cast<const TemplateParameterEntity*>(args[1]->entity);
        const auto* alternate=input?ClassOf(member->qualifier):nullptr;
        if(!alternate||state.alternate||alternate==state.formation||alternate->scope||alternate->complete||
           alternate->layout!=FactState::NotStarted||alternate->templ->definition||alternate->templ->specialization_location||
           !same_type(transform_argument(input,state.remove_ref,transform_member(state.remove_ref)),
                      h->parameters[1]->type))return false;
        if(!record_formations_.emplace(form,0).second||
           !inert_functions_.emplace(f,InertPattern{InertRole::Factory,result,found->second}).second)return false;
        state.alternate=alternate;
        return true;
    }

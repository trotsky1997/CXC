// SPDX-License-Identifier: Apache-2.0
// Nested type projection and one pointer partial. The five names come
// from the checked primary, in order, and must agree on every binding.
    struct IteratorTraits {
        const ClassEntity* partial=nullptr;
        const ClassEntity* tag=nullptr;
        const Identifier* names[5]{};
    };
    std::unordered_map<const ClassEntity*,IteratorTraits> iterator_traits_;

    bool iterator_alias_binding(const ClassEntity* c,const Binding* b,const Identifier* name) {
        if(!b||!name||b->name!=name||b->kind!=BindingKind::TypeAlias||b->access!=Access::Public||
           b->declared_in!=c->scope||b->aligned_alias||b->hidden||b->invisible||b->introduced_by_using||
           !b->entity||b->entity->kind!=EntityKind::Typedef||b->entity->owner!=c->scope||
           !same_type(b->type,b->entity->type))return false;
        const auto* e=graph_.names.find(c->scope,name);
        return e&&e->type==b&&!e->value&&!e->tag;
    }
    bool iterator_nested_type(const AliasDecl& a,const TemplateParameterEntity* p) {
        const auto* n=transform_name(a.type);
        const auto* t=a.declared->type;
        if(!plain_name(n)||n->global||!n->typename_keyword||n->components.size!=2||
           n->components[0].identifier!=p->name||n->last().identifier!=a.name||
           t->kind!=TypeKind::TemplateParameter||t->cv||!t->entity||
           t->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* m=static_cast<const TemplateParameterEntity*>(t->entity);
        return m->name==a.name&&!m->non_type&&!m->pack&&!m->template_template&&!m->expression&&
            m->canonical&&m->canonical->name==a.name&&same_type(m->qualifier,p->type)&&
            same_type(m->canonical->qualifier,p->type);
    }
    // The unevaluated pointer subtraction in the partial computes a type.
    // Require both null operands, their written casts and the LP64 result.
    static bool iterator_null_character_pointer(const Expr* e) {
        if(!e||e->kind!=ExprKind::Cast||!e->facts||e->facts->entity||e->facts->category!=ValueCategory::PRValue)return false;
        const auto& x=static_cast<const CastExpr&>(*e);
        const auto* t=e->facts->type;
        const auto* p=t?t->element:nullptr;
        const auto* arg=x.operand;
        if(!t||t->kind!=TypeKind::Pointer||t->cv||!p||p->kind!=TypeKind::Fundamental||p->cv!=kConst||
           p->fundamental!=FundamentalType::Char||x.cast!=TokenKind::KW_STATIC_CAST||!x.type||
           x.type->specifiers.size!=2||x.type->specifiers[0].kind!=DeclSpecKind::Keyword||
           x.type->specifiers[0].keyword!=TokenKind::KW_CONST||x.type->specifiers[1].kind!=DeclSpecKind::Keyword||
           x.type->specifiers[1].keyword!=TokenKind::KW_CHAR||
           !cast_reference_declarator(x.type->declarator,TokenKind::OP_STAR,true,false)||
           !arg||arg->kind!=ExprKind::KeywordLiteral||static_cast<const KeywordLiteralExpr&>(*arg).keyword!=TokenKind::KW_NULLPTR||
           !arg->facts||arg->facts->entity||arg->facts->category!=ValueCategory::PRValue)return false;
        const auto* nil=arg->facts->type;
        return nil&&nil->kind==TypeKind::Fundamental&&!nil->cv&&nil->fundamental==FundamentalType::NullptrT;
    }
    bool iterator_difference(const TypeId* id,const Type* actual) {
        if(!id||id->specifiers.size!=1||id->specifiers[0].kind!=DeclSpecKind::Decltype||
           !selector_empty_declarator(id->declarator)||!wide_signed(actual)||actual->cv)return false;
        const auto* e=id->specifiers[0].operand;
        if(!e||e->kind!=ExprKind::Binary||!e->facts||e->facts->entity||
           e->facts->category!=ValueCategory::PRValue||!same_type(e->facts->type,actual))return false;
        const auto& b=static_cast<const BinaryExpr&>(*e);
        return b.op==TokenKind::OP_MINUS&&iterator_null_character_pointer(b.left)&&
            iterator_null_character_pointer(b.right)&&same_type(b.left->facts->type,b.right->facts->type);
    }
    static bool iterator_wrapper(const TypeId* written,const Type* t,const TemplateParameterEntity* p,bool pointer) {
        return written&&written->specifiers.size==1&&written->specifiers[0].kind==DeclSpecKind::Name&&
            expected_param_name(written->specifiers[0].name,p->name)&&
            cast_reference_declarator(written->declarator,pointer?TokenKind::OP_STAR:TokenKind::OP_AMP,true,false)&&
            t&&!t->cv&&t->kind==(pointer?TypeKind::Pointer:TypeKind::LValueReference)&&t->element&&
            t->element->canonical==p->type->canonical;
    }
    bool iterator_pointer_member(const ClassEntity* c,const AliasDecl& a,const TemplateParameterEntity* p,
                                 uint32_t i,IteratorTraits& projection) {
        const auto* t=a.declared->type;
        if(!i)return iterator_difference(a.type,t);
        if(i==2||i==3)return iterator_wrapper(a.type,t,p,i==2);
        const auto* n=transform_name(a.type);
        if(!n||n->typename_keyword||n->components.size!=1||graph_.names.find(c->scope,n->last().identifier)||
           graph_.names.find(c->scope->parent,n->last().identifier))return false;
        if(i==1) {
            const auto* cv=transform_named_alias(n,c->owner);
            const auto it=cv_compositions_.find(cv);
            return it!=cv_compositions_.end()&&!it->second.ref_first&&
                selector_written_type_arg(n->last().arguments[0],p->name)&&
                same_type(transform_argument(t,cv,transform_member(cv)),p->type);
        }
        const auto* tag=ClassOf(t);
        if(!tag||t->cv||tag->owner!=c->owner||!expected_param_name(n,tag->name)||!same_type(t,tag->type))return false;
        projection.tag=tag;
        // Random access, bidirectional, forward and input, all public.
        for(unsigned depth=0;depth<4;++depth) {
            const auto it=type_tags_.find(tag);
            if(it==type_tags_.end())return false;
            tag=it->second;
        }
        return !tag;
    }
    bool iterator_partial_head(const TemplateDecl& t,const ClassEntity* c,const ClassSpecifier* w) {
        const auto* f=c->templ;
        const auto* h=f->head;
        const auto* scope=f->definition_parameters;
        if(!h||h->count!=1||h->trailing_pack!=1||!h->parameters||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           !scope||scope->parent!=c->owner||c->scope->parent!=scope||f->role!=TemplateRole::Partial||
           !f->dependent||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           f->definition_state!=FactState::NotStarted||f->partial||f->partials||f->next_partial||f->partial_positions||
           f->alias_stand_in||f->argument_count!=1||!f->arguments||!f->binding||f->binding->entity!=c||
           !same_type(f->binding->type,c->type)||w->name->last().arguments.size!=1)return false;
        const auto* p=h->parameters[0];
        const auto& arg=w->name->last().arguments[0];
        return selector_type_head(t.parameters->parameters[0],p,scope,0,false,h->defaults?h->defaults[0]:nullptr,
                   h->default_values?h->default_values[0]:nullptr)&&p->owner==scope&&!graph_.names.find(c->scope,p->name)&&
            !arg.pack&&!arg.expression&&iterator_wrapper(arg.type,f->arguments[0],p,true);
    }
    bool iterator_traits_declaration(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||t.kind!=DeclKind::Template||!t.parameters||
           t.parameters->parameters.size!=1||TemplateConstraint(t)||!t.declaration||t.declaration->kind!=DeclKind::Class)return false;
        const auto& d=static_cast<const ClassDecl&>(*t.declaration);
        const auto* w=d.specifier.kind==DeclSpecKind::Class?d.specifier.class_specifier:nullptr;
        if(!w||w->members.size!=5||w->key!=TokenKind::KW_STRUCT||w->final||w->has_base_clause||!w->bases.empty()||
           w->attributes||w->storage||w->pack||!w->name||w->name->global||w->name->dependent_qualifier||
           w->name->typename_keyword||w->name->components.size!=1||w->name->last().kind!=NameComponentKind::Identifier||
           w->name->last().template_keyword)return false;
        const bool partial=w->name->last().has_arguments;
        const auto* c=partial?selector_definition(w,t.location):inert_record_primary(t,owner,w,1,true);
        const auto* f=c?c->templ:nullptr;
        if(!f||f->definition!=w||!idle_empty_record(c,true)||c->owner!=owner||!c->scope||c->scope->entity!=c||
           c->scope->kind!=ScopeKind::Class||c->scope->directives||c->key!=w->key||c->name!=w->name->last().identifier||
           c->bases||c->base_count||!checked_type(c->type)||ClassOf(c->type)!=c||c->type->cv)return false;
        IteratorTraits projection;
        if(partial) {
            const auto it=iterator_traits_.find(f->pattern);
            if(it==iterator_traits_.end()||it->second.partial||f->pattern->templ->partials!=c||
               f->pattern->owner!=owner||f->pattern->name!=c->name||!iterator_partial_head(t,c,w))return false;
            projection=it->second;
            projection.partial=c;
        }else if(!f->partials||!f->partials->templ||f->partials->templ->next_partial||f->partial_positions)return false;
        const auto* p=f->head->parameters[0];
        const auto* b=c->scope->bindings;
        for(uint32_t i=0;i<5;++i) {
            const auto* member=w->members[i];
            if(!member||member->kind!=DeclKind::Alias||!step(member->location))return false;
            const auto& a=static_cast<const AliasDecl&>(*member);
            if(a.attributes||!a.type||a.declared!=b||!iterator_alias_binding(c,b,a.name))return false;
            if(partial) {
                if(a.name!=projection.names[i]||!iterator_pointer_member(c,a,p,i,projection))return false;
            }else {
                if(!iterator_nested_type(a,p))return false;
                projection.names[i]=a.name;
            }
            b=b->next;
        }
        if(b||!type_only_patterns_.insert(c).second)return false;
        if(partial) {
            iterator_traits_.at(f->pattern)=projection;
            ++out_.type_only_template_partial_checks;
        }else if(!iterator_traits_.emplace(c,projection).second)return false;
        // The report partitions templates into alias-bearing and empty
        // declarations. One check covers the complete ordered alias set.
        ++out_.type_only_template_checks;
        ++out_.type_only_template_alias_checks;
        return true;
    }
    // The algorithm declarations can form an incomplete dependent
    // specialization or extract the difference type for char*. Reconcile
    // the entire concrete specialization, even for unevaluated uses.
    bool iterator_traits_instance(const SpecializationKey& key,const Entity* entity) {
        const auto* c=entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(entity):nullptr;
        const auto* f=c?c->templ:nullptr;
        const auto* primary=key.primary->kind==EntityKind::Class?static_cast<const ClassEntity*>(key.primary):nullptr;
        const auto it=iterator_traits_.find(primary);
        if(it==iterator_traits_.end())return !f||!iterator_traits_.contains(f->pattern);
        const auto& projection=it->second;
        if(key.count!=1||!key.arguments||!f||f->role!=TemplateRole::Specialization||f->pattern!=primary||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           f->definition||f->definition_parameters||f->argument_count!=1||!f->arguments||
           !same_type(f->arguments[0],key.arguments[0])||c->owner!=primary->owner||c->name!=primary->name||
           c->layout!=FactState::NotStarted||!checked_type(c->type)||ClassOf(c->type)!=c||c->type->cv)return false;
        const auto* arg=f->arguments[0];
        if(f->dependent) {
            if(c->complete||c->scope||f->partial||f->definition_state!=FactState::NotStarted||arg->cv||
               arg->kind!=TypeKind::TemplateParameter||!arg->entity||arg->entity->kind!=EntityKind::TemplateParameter)return false;
            const auto* p=static_cast<const TemplateParameterEntity*>(arg->entity);
            return !p->non_type&&!p->pack&&!p->template_template&&!p->qualifier&&!p->expression&&p->canonical==p;
        }
        if(f->partial!=projection.partial||f->definition_state!=FactState::Done||!idle_empty_record(c)||
           !c->scope||c->scope->kind!=ScopeKind::Class||c->scope->entity!=c||c->scope->directives||
           c->bases||c->base_count||arg->kind!=TypeKind::Pointer||arg->cv||!arg->element||arg->element->cv||
           arg->element->kind!=TypeKind::Fundamental||arg->element->fundamental!=FundamentalType::Char)return false;
        const auto* b=c->scope->bindings;
        for(uint32_t i=0;i<5;++i) {
            if(!step(f->specialization_location)||!iterator_alias_binding(c,b,projection.names[i]))return false;
            const auto* t=b->type;
            if(t->cv||(!i&&!wide_signed(t))||(i==1&&!same_type(t,arg->element))||(i==2&&!same_type(t,arg))||
               (i==3&&(t->kind!=TypeKind::LValueReference||!same_type(t->element,arg->element)))||
               (i==4&&!same_type(t,projection.tag->type)))return false;
            b=b->next;
        }
        return !b;
    }

// Exact declaration-only boolean type selectors.
// No class storage, value/member call, general constraint or runtime admission.
    struct BoolSelectorPattern {
        bool enable=false;
        const Identifier* member=nullptr;
        const ClassEntity* partial=nullptr;
    };
    std::unordered_map<const Binding*,const ClassEntity*> bool_selector_forward_aliases_;
    bool bool_selector_indexed_=false;
    std::unordered_map<const ClassSpecifier*,const ClassEntity*> bool_selector_definitions_;
    std::unordered_map<const ClassEntity*,BoolSelectorPattern> bool_selector_patterns_;
    static bool selector_empty_declarator(const Declarator* x) {
        return !x||(x->abstract&&!x->name&&!x->nested&&x->pointers.empty()&&x->suffixes.empty()&&!x->attributes&&
            x->pack==PackPosition::None&&!x->c_prototype_star&&!x->c_nested_type_attributes);
    }
    static bool selector_void_default(const TypeId* x) {
        return x&&x->specifiers.size==1&&x->specifiers[0].kind==DeclSpecKind::Keyword&&
            x->specifiers[0].keyword==TokenKind::KW_VOID&&selector_empty_declarator(x->declarator);
    }
    static bool selector_written_type_arg(const TemplateArgument& arg,const Identifier* name) {
        if(arg.pack)return false;
        const Name* n=nullptr;
        if(arg.type) {
            if(arg.expression||arg.type->specifiers.size!=1||arg.type->specifiers[0].kind!=DeclSpecKind::Name||
               !selector_empty_declarator(arg.type->declarator))return false;
            n=arg.type->specifiers[0].name;
        }else if(arg.expression&&arg.expression->kind==ExprKind::Id)n=static_cast<const IdExpr*>(arg.expression)->name;
        return plain_name(n)&&!n->global&&n->components.size==1&&n->last().identifier==name;
    }
    bool selector_bool_head(const TemplateParameter* wp,const TemplateParameterEntity* p,
                            const Scope* scope,bool named,uint32_t index=0,const Expr* initial=nullptr) {
        if(!wp||wp->kind!=TemplateParameterKind::NonType||wp->pack||wp->default_type||wp->default_value!=initial||
           wp->specifiers.size!=1||wp->specifiers[0].kind!=DeclSpecKind::Keyword||
           wp->specifiers[0].keyword!=TokenKind::KW_BOOL||
           !p||!p->non_type||p->pack||p->template_template||p->index!=index||!p->canonical||!p->type||
           !p->value_type||p->value_type->kind!=TypeKind::Fundamental||p->value_type->fundamental!=FundamentalType::Bool||
           p->value_type->cv||!checked_type(p->value_type)||!checked_type(p->type)||
           !scope||scope->kind!=ScopeKind::TemplateParameters)return false;
        const auto* id=nttp_name(wp);
        if(!named)return !id&&!wp->name&&!p->name&&selector_empty_declarator(wp->declarator);
        if(!id||p->name!=id)return false;
        const auto* entry=graph_.names.find(scope,id);const auto* b=entry?entry->value:nullptr;
        return b&&b->kind==BindingKind::TemplateValue&&b->entity==p&&b->declared_in==scope&&same_type(b->type,p->value_type);
    }
    bool selector_type_head(const TemplateParameter* wp,const TemplateParameterEntity* p,const Scope* scope,
                            uint32_t position,bool default_void,const TypeId* stored_default,const Expr* stored_value,
                            const Identifier* outer_default=nullptr) {
        if(!wp||wp->kind!=TemplateParameterKind::Type||!wp->name||wp->pack||wp->default_value||
           !p||p->non_type||p->template_template||p->pack||p->name!=wp->name||p->index!=position||
           !p->type||p->type->kind!=TypeKind::TemplateParameter||p->type->cv||!p->canonical||!checked_type(p->type)||
           !scope||scope->kind!=ScopeKind::TemplateParameters||stored_value)return false;
        if(outer_default) {
            if(default_void||!wp->default_type||stored_default!=wp->default_type||
               !expected_param_name(transform_name(stored_default),outer_default))return false;
        }else if(default_void) {
            if(!selector_void_default(wp->default_type)||stored_default!=wp->default_type)return false;
        }else if(wp->default_type||stored_default)return false;
        const auto* entry=graph_.names.find(scope,wp->name);const auto* b=entry?entry->type:nullptr;
        return b&&b->entity&&b->entity->kind==EntityKind::TemplateParameter&&b->declared_in==scope&&
            static_cast<const TemplateParameterEntity*>(b->entity)->canonical==p->canonical&&same_type(b->type,p->type);
    }
    const ClassEntity* selector_definition(const ClassSpecifier* spec,uint32_t loc) {
        if(!bool_selector_indexed_) {
            bool_selector_indexed_=true;
            std::vector<const Scope*> work{graph_.global};
            while(!work.empty()) {
                const auto* scope=work.back();work.pop_back();
                if(!scope||!step(loc))return nullptr;
                for(const auto* child=scope->children;child;child=child->next_sibling) {
                    if(!step(loc))return nullptr;
                    if(child->kind==ScopeKind::Namespace||child->kind==ScopeKind::TemplateParameters)work.push_back(child);
                    else if(child->kind==ScopeKind::Class&&child->entity&&child->entity->kind==EntityKind::Class) {
                        const auto* cls=static_cast<const ClassEntity*>(child->entity);
                        const auto* f=cls->templ;
                        if(cls->scope!=child||!cls->owner||cls->owner->kind!=ScopeKind::Namespace||!f||
                           !f->definition||(f->role!=TemplateRole::Template&&f->role!=TemplateRole::Partial))continue;
                        if(!bool_selector_definitions_.emplace(f->definition,cls).second)return nullptr;
                    }
                }
            }
        }
        const auto it=bool_selector_definitions_.find(spec);
        return it==bool_selector_definitions_.end()?nullptr:it->second;
    }
    bool selector_member(const ClassEntity* cls,const AliasDecl& a,const TemplateParameterEntity* p) {
        const auto* b=a.declared;const auto* scope=cls->scope;
        if(a.attributes||!a.name||!a.type||a.type->specifiers.size!=1||a.type->specifiers[0].kind!=DeclSpecKind::Name||
           !selector_empty_declarator(a.type->declarator))return false;
        const auto* n=a.type->specifiers[0].name;
        if(!plain_name(n)||n->global||n->components.size!=1||n->last().identifier!=p->name)return false;
        const auto* entry=graph_.names.find(scope,a.name);
        return entry&&entry->type==b&&b&&b->kind==BindingKind::TypeAlias&&!b->aligned_alias&&
            b->entity&&b->entity->kind==EntityKind::Typedef&&b->entity->owner==scope&&b->declared_in==scope&&
            same_type(b->type,b->entity->type)&&same_type(b->type,p->type);
    }
    bool type_only_bool_selector(const TemplateDecl& t,const Scope* guard_owner=nullptr) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class)return false;
        const auto head_count=list->parameters.size;
        if(head_count<1||head_count>3)return false;
        for(const auto* param:list->parameters)if(!param||!step(t.location))return false;
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* w=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||w->has_base_clause||!w->bases.empty()||w->attributes||w->pack||
           !w->name||w->name->global||w->name->dependent_qualifier||w->name->components.size!=1||
           w->name->last().kind!=NameComponentKind::Identifier||w->name->last().template_keyword||w->members.size>1)return false;
        const bool partial=w->name->last().has_arguments;
        if((!partial&&!guard_owner&&(head_count<2||list->parameters[0]->kind!=TemplateParameterKind::NonType))||
           (partial&&(!w->members.size||(head_count>2)||w->name->last().arguments.size!=head_count+1)))return false;
        const auto* cls=selector_definition(w,t.location);
        const auto* f=cls?cls->templ:nullptr;const auto* h=f?f->head:nullptr;
        if(!cls||!f||!h||f->definition!=w||(partial?f->role!=TemplateRole::Partial:f->role!=TemplateRole::Template)||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||!cls->scope||cls->scope->entity!=cls||
           !f->definition_parameters||cls->scope->parent!=f->definition_parameters||
           cls->name!=w->name->last().identifier||!cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||
           !checked_type(cls->type)||!cls->complete||!cls->empty||cls->anonymous||cls->dynamic||cls->polymorphic||
           cls->members||cls->member_count||cls->bases||cls->base_count||cls->user_declared_constructor||
           cls->has_conversion_functions||cls->dependent_bases||cls->inherits_constructors||cls->members_initialized||
           cls->pack||cls->packed||cls->may_alias||cls->alignment_request||
           h->count!=head_count||h->trailing_pack!=head_count||!h->parameters)return false;
        const auto* entry=graph_.names.find(cls->owner,cls->name);const auto* tag=entry?entry->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||tag->declared_in!=cls->owner||tag->name!=cls->name)return false;
        if(guard_owner) {
            if(head_count==(partial?1u:2u))return enum_selector_class(t,guard_owner,cls,tag,partial);
            return integral_guard_class(t,guard_owner,cls,tag,partial);
        }
        const bool enable=partial?head_count==1:head_count==2;
        const auto start=partial?0u:1u;
        if(!partial) {
            if(tag->entity!=cls||!selector_bool_head(list->parameters[0],h->parameters[0],f->definition_parameters,false)||
               (h->defaults&&h->defaults[0])||(h->default_values&&h->default_values[0])||
               w->members.size!=(enable?0u:1u))return false;
        }
        for(uint32_t i=start;i<head_count;++i)
            if(!selector_type_head(list->parameters[i],h->parameters[i],f->definition_parameters,i,
                !partial&&enable&&i==1,h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr))return false;
        const AliasDecl* member=nullptr;
        if(w->members.size) {
            if(!w->members[0]||w->members[0]->kind!=DeclKind::Alias||!step(w->members[0]->location))return false;
            member=&static_cast<const AliasDecl&>(*w->members[0]);
            const auto target=partial?head_count-1:1;
            if(!selector_member(cls,*member,h->parameters[target]))return false;
        }
        if(partial) {
            const auto* primary=f->pattern;
            auto found=bool_selector_patterns_.find(primary);
            if(!primary||tag->entity!=primary||found==bool_selector_patterns_.end()||found->second.enable!=enable||
               found->second.partial||!member||(!enable&&member->name!=found->second.member)||
               f->argument_count!=head_count+1||!f->arguments||!primary->templ||!primary->templ->head)return false;
            const auto& first=w->name->last().arguments[0];
            auto* e=bare(first.expression);
            if(first.type||first.pack||!e||e->kind!=ExprKind::KeywordLiteral||
               static_cast<const KeywordLiteralExpr*>(e)->keyword!=(enable?TokenKind::KW_TRUE:TokenKind::KW_FALSE))return false;
            const auto* arg=f->arguments[0];
            const auto* bp=primary->templ->head->parameters[0];
            if(!bp||!arg||arg->kind!=TypeKind::Value||arg->entity||arg->bound!=(enable?1u:0u)||
               !same_type(arg->element,bp->value_type)||!checked_type(arg))return false;
            for(uint32_t i=0;i<head_count;++i)
                if(!selector_written_type_arg(w->name->last().arguments[i+1],list->parameters[i]->name)||
                   !same_type(f->arguments[i+1],h->parameters[i]->type))return false;
            found->second.partial=cls;found->second.member=member->name;
        }else if(!bool_selector_patterns_.emplace(cls,BoolSelectorPattern{enable,member?member->name:nullptr,nullptr}).second)return false;
        if(!type_only_patterns_.insert(cls).second)return false;
        ++out_.type_only_template_checks;
        if(member)++out_.type_only_template_alias_checks;
        // Only the already fully verified empty primary is missing a
        // member, by definition. Distinct evidence, not a counted alias.
        else if(!partial&&enable)++out_.type_only_selector_empty_primary_checks;
        else return false;
        if(partial)++out_.type_only_template_partial_checks;
        return true;
    }
    bool type_only_bool_selector_alias(const TemplateDecl& t,const Scope* guard_owner=nullptr) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||TemplateConstraint(t)||!d||d->kind!=DeclKind::Alias||
           (list->parameters.size!=2&&list->parameters.size!=3))return false;
        const uint32_t count=list->parameters.size;const bool enable=count==2;
        const auto& alias=static_cast<const AliasDecl&>(*d);
        const auto* b=alias.declared;
        if(alias.attributes||!alias.name||!alias.type||alias.type->specifiers.size!=1||
           alias.type->specifiers[0].kind!=DeclSpecKind::Name||!selector_empty_declarator(alias.type->declarator)||
           !b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||b->entity->kind!=EntityKind::AliasTemplate||
           !b->declared_in||b->declared_in->kind!=ScopeKind::Namespace||b->entity->owner!=b->declared_in||b->name!=alias.name||
           !same_type(b->type,b->entity->type))return false;
        const auto* a=static_cast<const AliasTemplateEntity*>(b->entity);const auto* h=a->head;
        const auto* entry=graph_.names.find(b->declared_in,alias.name);
        if(!entry||entry->type!=b||!h||h->count!=count||h->trailing_pack!=count||!h->parameters||a->discarded||
           (h->defaults&&h->defaults[0])||(h->default_values&&h->default_values[0]))return false;
        const auto* p=h->parameters[0];const auto* scope=p?p->owner:nullptr;
        if(guard_owner)return integral_guard_alias(t,guard_owner,b,a,scope);
        if(!scope||scope->parent!=b->declared_in||
           !selector_bool_head(list->parameters[0],p,scope,true))return false;
        for(uint32_t i=1;i<count;++i)
            if(!selector_type_head(list->parameters[i],h->parameters[i],scope,i,enable&&i==1,
                h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr))return false;
        const auto* n=alias.type->specifiers[0].name;
        if(!n||n->global||!n->typename_keyword||n->components.size!=2)return false;
        const auto& first=n->components[0];const auto& last=n->components[1];
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||
           first.arguments.size!=count||last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments)return false;
        const auto& arg=first.arguments[0];
        if(arg.pack||arg.type||!unqualified_id(arg.expression,nttp_name(list->parameters[0])))return false;
        const auto* ty=a->type;
        if(!ty||ty->kind!=TypeKind::TemplateParameter||ty->cv||!ty->entity||ty->entity->kind!=EntityKind::TemplateParameter||
           !checked_type(ty))return false;
        const auto* m=static_cast<const TemplateParameterEntity*>(ty->entity);
        if(m->name!=last.identifier||m->non_type||m->pack||m->template_template||!m->qualifier||!m->canonical||
           m->canonical->name!=last.identifier||!m->canonical->qualifier||
           !same_type(m->qualifier,m->canonical->qualifier))return false;
        const auto* qt=m->qualifier;
        const auto* inst=qt->kind==TypeKind::Class&&!qt->cv&&qt->entity&&qt->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(qt->entity):nullptr;
        const auto* f=inst?inst->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||!f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||!f->pattern||
           f->argument_count!=count||!f->arguments||!value_parameter_identity(f->arguments[0],p)||
           !same_type(qt,inst->type))return false;
        const auto found=bool_selector_patterns_.find(f->pattern);
        if(found==bool_selector_patterns_.end()||found->second.enable!=enable||
           !found->second.partial||found->second.member!=last.identifier)return false;
        const auto* declared=graph_.names.find(b->declared_in,first.identifier);
        if(f->pattern->owner!=b->declared_in||f->pattern->name!=first.identifier||!declared||!declared->tag||
           !IsClassTemplate(declared->tag)||declared->tag->entity!=f->pattern||declared->tag->declared_in!=b->declared_in)return false;
        for(uint32_t i=1;i<count;++i)
            if(!selector_written_type_arg(first.arguments[i],list->parameters[i]->name)||
               !same_type(f->arguments[i],h->parameters[i]->type))return false;
        if(!enable&&!bool_selector_forward_aliases_.emplace(b,f->pattern).second)return false;
        ++out_.type_only_forward_alias_checks;
        return true;
    }

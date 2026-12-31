// Declaration-only one-parameter forwarding alias to an already checked
// type-only pattern. The dependent nested-name retains its own semantics;
// no runtime object/member/ABI or arbitrary alias substitution is admitted.
    bool type_only_forwarding_alias(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||list->parameters.size!=1||TemplateConstraint(t)||!d||d->kind!=DeclKind::Alias)return false;
        const auto* wp=list->parameters[0];const auto& alias=static_cast<const AliasDecl&>(*d);
        if(!wp||wp->kind!=TemplateParameterKind::Type||!wp->name||wp->pack||wp->default_type||wp->default_value||
           alias.attributes||!alias.name||!alias.type||!step(t.location))return false;
        const auto empty_declarator=[](const Declarator* x) {
            return !x||(x->abstract&&!x->name&&!x->nested&&x->pointers.empty()&&x->suffixes.empty()&&!x->attributes&&
                x->pack==PackPosition::None&&!x->c_prototype_star&&!x->c_nested_type_attributes);
        };
        const auto* at=alias.type;
        if(at->specifiers.size!=1||at->specifiers[0].kind!=DeclSpecKind::Name||!empty_declarator(at->declarator))return false;
        const auto* n=at->specifiers[0].name;
        if(!n||n->global||!n->typename_keyword||n->components.size!=2)return false;
        const auto& first=n->components[0];const auto& last=n->components[1];
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||
           first.arguments.size!=1||last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments)return false;
        const auto& arg=first.arguments[0];
        if(arg.pack)return false;
        const Name* argname=nullptr;
        if(arg.type) {
            const auto* x=arg.type;
            if(arg.expression||x->specifiers.size!=1||x->specifiers[0].kind!=DeclSpecKind::Name||!empty_declarator(x->declarator))return false;
            argname=x->specifiers[0].name;
        } else if(arg.expression&&arg.expression->kind==ExprKind::Id)argname=static_cast<const IdExpr*>(arg.expression)->name;
        if(!plain_name(argname)||argname->global||argname->components.size!=1||argname->last().identifier!=wp->name)return false;
        const auto* b=alias.declared;
        if(!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||b->entity->kind!=EntityKind::AliasTemplate||
           b->name!=alias.name||!b->declared_in||b->declared_in->kind!=ScopeKind::Namespace||
           b->entity->owner!=b->declared_in||!same_type(b->type,b->entity->type))return false;
        const auto* ae=static_cast<const AliasTemplateEntity*>(b->entity);const auto* h=ae->head;
        const auto* entry=graph_.names.find(b->declared_in,alias.name);
        if(!entry||entry->type!=b||!h||h->count!=1||h->trailing_pack!=1||!h->parameters||ae->discarded||
           (h->defaults&&h->defaults[0])||(h->default_values&&h->default_values[0]))return false;
        const auto* p=h->parameters[0];
        if(!p||p->non_type||p->pack||p->template_template||p->name!=wp->name||p->index!=0||!p->canonical||
           !p->type||p->type->kind!=TypeKind::TemplateParameter||p->type->cv||!checked_type(p->type)||
           !p->owner||p->owner->kind!=ScopeKind::TemplateParameters||p->owner->parent!=b->declared_in)return false;
        const auto* pe=graph_.names.find(p->owner,wp->name);const auto* pb=pe?pe->type:nullptr;
        if(!pb||pb->kind!=BindingKind::Type||pb->entity!=p||pb->declared_in!=p->owner||!same_type(pb->type,p->type))return false;
        // Actual dependent-member placeholder is interned by (qualifier,
        // name), not guessed from spelling or collapsed to a deducible T.
        const auto* ty=ae->type;
        if(!ty||ty->kind!=TypeKind::TemplateParameter||ty->cv||!ty->entity||ty->entity->kind!=EntityKind::TemplateParameter||!checked_type(ty))return false;
        const auto* member=static_cast<const TemplateParameterEntity*>(ty->entity);
        if(member->name!=last.identifier||member->non_type||member->pack||member->template_template||!member->qualifier||
           !member->canonical||member->canonical->name!=last.identifier||!member->canonical->qualifier||
           !same_type(member->qualifier,member->canonical->qualifier))return false;
        const auto* qt=member->qualifier;
        const auto* instance=qt->kind==TypeKind::Class&&!qt->cv&&qt->entity&&qt->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(qt->entity):nullptr;
        const auto* f=instance?instance->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||!f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||!f->pattern||
           !type_only_patterns_.contains(f->pattern)||f->argument_count!=1||!f->arguments||
           !same_type(f->arguments[0],p->type)||!same_type(f->arguments[0],p->canonical->type)||
           !same_type(qt,instance->type))return false;
        const auto* primary=f->pattern;const auto* pf=primary->templ;const auto* ph=pf?pf->head:nullptr;
        const auto* selected=graph_.names.find(b->declared_in,first.identifier);
        const auto* tag=selected?selected->tag:nullptr;
        if(primary->name!=first.identifier||primary->owner!=b->declared_in||!tag||!IsClassTemplate(tag)||
           tag->entity!=primary||tag->declared_in!=b->declared_in||!pf||pf->role!=TemplateRole::Template||
           !ph||ph->count!=1||!ph->parameters||!ph->parameters[0]||!primary->scope)return false;
        if(auto inherited=enum_wrappers_.find(primary);inherited!=enum_wrappers_.end()) {
            if(last.identifier!=inherited->second||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
               graph_.names.find(primary->scope,last.identifier))return false;
            forwarded_shapes_.insert(primary);
            ++out_.type_only_forward_alias_checks;
            return true;
        }
        const auto* me=graph_.names.find(primary->scope,last.identifier);const auto* mb=me?me->type:nullptr;
        if(!mb||mb->kind!=BindingKind::TypeAlias||mb->aligned_alias||mb->declared_in!=primary->scope||!mb->entity||
           mb->entity->kind!=EntityKind::Typedef||mb->entity->owner!=primary->scope||
           !same_type(mb->type,mb->entity->type))return false;
        if(auto it=builtin_transforms_.find(primary);it!=builtin_transforms_.end()) {
            if(!it->second||mb!=it->second||!NativeStrictTemplateAudit::unconstrained(analyzer_,h))return false;
            forwarded_shapes_.insert(primary);
        }else {
            if(!same_type(mb->type,ph->parameters[0]->type))return false;
            remember_transform_forward(b,primary);
        }
        ++out_.type_only_forward_alias_checks;return true;
    }

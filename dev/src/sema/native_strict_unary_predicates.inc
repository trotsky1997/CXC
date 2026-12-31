// Exact declaration-only unary type predicate shapes. Inheritance serves
// only canonical bool member identity, never runtime object/ABI safety.
    enum class UnaryPredicateKind : uint8_t { None,Const,Lvalue,Rvalue,Pointer,Owner };
    struct UnaryPredicate {const ClassEntity* partial=nullptr;UnaryPredicateKind kind=UnaryPredicateKind::None;const Scope* alias_scope=nullptr;};
    std::unordered_map<const ClassEntity*,UnaryPredicate> unary_predicates_;
    UnaryPredicateKind unary_partial_kind(const TemplateArgument& arg,const Type* actual,
                                           const TemplateParameterEntity* p,const Identifier* name) {
        if(arg.pack||arg.expression||!arg.type||!actual||!p||!name||!checked_type(actual))return UnaryPredicateKind::None;
        const auto* t=arg.type;const auto* d=t->declarator;const Name* n=nullptr;bool is_const=false;
        for(const auto& spec:t->specifiers) {
            if(spec.kind==DeclSpecKind::Name&&!n)n=spec.name;
            else if(spec.kind==DeclSpecKind::Keyword&&spec.keyword==TokenKind::KW_CONST&&!is_const)is_const=true;
            else return UnaryPredicateKind::None;
        }
        if(!plain_name(n)||n->global||n->components.size!=1||n->last().identifier!=name)return UnaryPredicateKind::None;
        if(is_const) {
            if(t->specifiers.size!=2||!selector_empty_declarator(d)||actual->kind!=TypeKind::TemplateParameter||
               actual->cv!=kConst||!same_type(actual->unqualified,p->type))return UnaryPredicateKind::None;
            return UnaryPredicateKind::Const;
        }
        if(t->specifiers.size!=1||!d||!d->abstract||d->name||d->nested||d->attributes||
           d->pack!=PackPosition::None||d->c_prototype_star||d->c_nested_type_attributes||
           d->pointers.size!=1||!d->suffixes.empty()||actual->cv||!same_type(actual->element,p->type))
            return UnaryPredicateKind::None;
        const auto& ptr=d->pointers[0];
        if(ptr.alternative||ptr.class_name||!ptr.cv.empty()||ptr.atomic)return UnaryPredicateKind::None;
        if(ptr.kind==TokenKind::OP_AMP&&actual->kind==TypeKind::LValueReference)return UnaryPredicateKind::Lvalue;
        if(ptr.kind==TokenKind::OP_LAND&&actual->kind==TypeKind::RValueReference)return UnaryPredicateKind::Rvalue;
        if(ptr.kind==TokenKind::OP_STAR&&actual->kind==TypeKind::Pointer)return UnaryPredicateKind::Pointer;
        return UnaryPredicateKind::None;
    }
    // The array trait has two partials in either declaration order. Never
    // turn this into an evaluated unary predicate. An actual selection,
    // explicit instantiation or member demand still needs a separate proof.
    struct ArrayDeclarations {
        const Scope* aliases;
        const ClassEntity* bounded=nullptr;
        const ClassEntity* unbounded=nullptr;
    };
    std::unordered_map<const ClassEntity*,ArrayDeclarations> array_declarations_;
    static bool array_argument(const ClassEntity* c) {
        const auto* f=c?c->templ:nullptr;
        return f&&f->role==TemplateRole::Partial&&f->argument_count==1&&f->arguments&&
            f->arguments[0]&&f->arguments[0]->kind==TypeKind::Array;
    }
    static bool array_family(const ClassEntity* primary) {
        const auto* f=primary?primary->templ:nullptr;
        const auto* a=f?f->partials:nullptr;
        const auto* b=array_argument(a)?a->templ->next_partial:nullptr;
        return array_argument(b)&&!b->templ->next_partial&&!f->partial_positions&&
            a->templ->pattern==primary&&b->templ->pattern==primary;
    }
    bool array_predicate(const TemplateDecl& t,const ClassEntity* c,const Scope* aliases,
                         const ClassEntity* primary) {
        const auto* f=c->templ;
        const auto* h=f->head;
        const auto* scope=f->definition_parameters;
        const auto* wp=t.parameters->parameters[0];
        const auto* p=h->parameters[0];
        if(!p||p->owner!=scope||!scope||scope->kind!=ScopeKind::TemplateParameters||
           scope->parent!=c->owner||h->argument_defaults||f->definition->storage||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h))return false;
        if(wp->name) {
            if(!selector_type_head(wp,p,scope,0,false,h->defaults?h->defaults[0]:nullptr,
                                   h->default_values?h->default_values[0]:nullptr))return false;
        }else if(c!=primary||wp->pack||wp->default_type||wp->default_value||p->name||p->index||
                  p->non_type||p->template_template||p->pack||!p->canonical||!p->type||p->type->cv||
                  p->type->kind!=TypeKind::TemplateParameter||!checked_type(p->type)||
                  (h->defaults&&h->defaults[0])||(h->default_values&&h->default_values[0]))return false;
        if(c==primary) {
            if(h->count!=1||f->pattern||!array_declarations_.emplace(c,ArrayDeclarations{aliases}).second)return false;
        }else {
            auto it=array_declarations_.find(primary);
            const auto* first=primary->templ->partials;
            if(it==array_declarations_.end()||it->second.aliases!=aliases||f->pattern!=primary||
               (c!=first&&c!=first->templ->next_partial))return false;
            const auto& arg=f->definition->name->last().arguments[0];
            const auto* type=f->arguments[0];
            const auto* suffix=element_suffix(arg.type,p->name,false);
            if(!suffix||arg.pack||arg.expression||type->cv||!same_type(type->element,p->type)||
               !checked_type(type))return false;
            if(h->count==2) {
                const auto* wn=t.parameters->parameters[1];
                const auto* n=h->parameters[1];
                if(!wn||!n||n->owner!=scope||wn->kind!=TemplateParameterKind::NonType||
                   wn->default_type||wn->default_value||(h->defaults&&h->defaults[1])||
                   (h->default_values&&h->default_values[1]))return false;
            }
            if(!element_array(t,c,*suffix,type))return false;
            auto& observed=suffix->bound?it->second.bounded:it->second.unbounded;
            if(observed)return false;
            observed=c;
        }
        if(!inert_class_templates_.insert(c).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }
    // A single dependent W<T> in an owner test can be reconciled with
    // the exact forward-declaration witness used by element transformations.
    // It neither completes W nor authorizes O<W<T>> to be selected.
    bool owner_predicate(const ClassEntity* c,const TemplateArgument& arg) {
        const auto* f=c->templ;
        const auto* primary=f->pattern;
        const auto* p=f->head->parameters[0];
        const auto* name=transform_name(arg.type);
        if(arg.pack||arg.expression||!name||name->components.size!=2||!primary||!primary->templ||
           !primary->templ->partial_positions||primary->templ->partials||
           !f->arguments[0]||!checked_type(f->arguments[0]))return false;
        if(opt_.primary&&f->arguments[0]->kind==TypeKind::Class&&
           ClassOf(f->arguments[0])==opt_.formation)return opt_predicate(c,name);
        const auto* type=element_formation(f->arguments[0],name->last(),ElementRole::Wrapper);
        if(!type||!same_type(type,p->type)||!selector_written_type_arg(name->last().arguments[0],p->name))
            return false;
        const auto* form=ClassOf(f->arguments[0]);
        const auto* target=form->templ->pattern;
        if(form->templ->dependent_repeats||!target->owner||target->templ->definition||
           !element_namespace(f->definition_parameters,name,target->owner,1)||
           !invoke_tag(target,target->owner,name->last())||
           !inert_class_templates_.insert(primary).second)return false;
        element_steps_.at(target).formation=form;
        return true;
    }
    bool type_only_unary_predicate(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class||
           (list->parameters.size!=1&&list->parameters.size!=2))return false;
        const auto* wp=list->parameters[0];
        if(!wp||wp->kind!=TemplateParameterKind::Type||!step(t.location))return false;
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* w=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||!w->has_base_clause||w->bases.size!=1||
           w->attributes||w->pack||!w->members.empty()||!w->name||w->name->global||w->name->dependent_qualifier||
           w->name->components.size!=1||w->name->last().kind!=NameComponentKind::Identifier||
           w->name->last().template_keyword)return false;
        const auto& wb=w->bases[0];const auto* bn=wb.name;
        if(wb.is_virtual||wb.virtual_first||wb.pack||wb.dependent||(wb.has_access&&wb.access!=TokenKind::KW_PUBLIC)||
           !plain_name(bn)||bn->global||(bn->components.size!=1&&bn->components.size!=3))return false;
        const bool partial=w->name->last().has_arguments;
        if(partial&&w->name->last().arguments.size!=1)return false;
        const auto* cls=selector_definition(w,t.location);const auto* f=cls?cls->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        if(!cls||!f||!h||f->definition!=w||(partial?f->role!=TemplateRole::Partial:f->role!=TemplateRole::Template)||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||!cls->scope||cls->scope->entity!=cls||
           !f->definition_parameters||cls->scope->parent!=f->definition_parameters||
           cls->name!=w->name->last().identifier||!cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||
           !checked_type(cls->type)||!cls->complete||!cls->empty||cls->anonymous||cls->dynamic||cls->polymorphic||
           cls->members||cls->member_count||cls->user_declared_constructor||cls->dependent_bases||cls->inherits_constructors||
           cls->members_initialized||cls->pack||cls->packed||cls->may_alias||cls->alignment_request||
           h->count!=list->parameters.size||h->trailing_pack!=h->count||!h->parameters)return false;
        const auto* family=partial?f->pattern:cls;
        const bool array=array_family(family);
        if(!array&&(bn->components.size!=1||h->count!=1||
           !selector_type_head(wp,h->parameters[0],f->definition_parameters,0,false,
               h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr)))return false;
        const auto* base=same_type_base(cls,partial);if(!base)return false;
        const auto* alias_scope=cls->owner;
        const auto* be=graph_.names.find(alias_scope,bn->last().identifier);
        // The pointer and storage implementations can live in a nested
        // namespace. Only absence of any local entry permits its enclosing
        // namespace's exact Boolean alias; a shadow never does.
        if(!be&&alias_scope->parent&&alias_scope->parent->kind==ScopeKind::Namespace) {
            alias_scope=alias_scope->parent;be=graph_.names.find(alias_scope,bn->last().identifier);
        }
        if(bn->components.size==3&&(alias_scope!=cls->owner->parent||
           !element_namespace(f->definition_parameters,bn,alias_scope,2)))return false;
        const auto* bb=be?be->type:nullptr;
        if(!bb||bb->kind!=BindingKind::TypeAlias||bb->aligned_alias||!bb->entity||bb->entity->kind!=EntityKind::Typedef||
           bb->declared_in!=alias_scope||bb->entity->owner!=alias_scope||!same_type(bb->type,base->type)||
           !same_type(bb->type,bb->entity->type))return false;
        const auto* entry=graph_.names.find(cls->owner,cls->name);const auto* tag=entry?entry->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||tag->declared_in!=cls->owner||tag->name!=cls->name)return false;
        if(array)return tag_mode(cls->owner)&&tag->entity==family&&!tag->hidden&&!tag->invisible&&
            !tag->introduced_by_using&&!bb->introduced_by_using&&array_predicate(t,cls,alias_scope,family);
        if(partial) {
            const auto* primary=f->pattern;auto it=unary_predicates_.find(primary);
            if(!primary||tag->entity!=primary||it==unary_predicates_.end()||it->second.partial||
               f->argument_count!=1||!f->arguments)return false;
            if(it->second.alias_scope!=alias_scope)return false;
            const auto& arg=w->name->last().arguments[0];
            auto kind=unary_partial_kind(arg,f->arguments[0],h->parameters[0],wp->name);
            if(kind==UnaryPredicateKind::None) {
                if(!tag_mode(cls->owner)||!owner_predicate(cls,arg))return false;
                kind=UnaryPredicateKind::Owner;
            }else if(alias_scope!=cls->owner&&kind!=UnaryPredicateKind::Pointer)return false;
            it->second.partial=cls;it->second.kind=kind;
        }else if(tag->entity!=cls||!unary_predicates_.emplace(cls,UnaryPredicate{nullptr,UnaryPredicateKind::None,alias_scope}).second)return false;
        if(!type_only_patterns_.insert(cls).second)return false;
        if(partial)++out_.unary_type_partial_checks;else ++out_.unary_type_primary_checks;
        return true;
    }
    bool audit_unary_predicates() {
        for(const auto& [cls,shape]:array_declarations_) {
            if(!step(UINT32_MAX))return false;
            if(!shape.bounded||!shape.unbounded||shape.bounded==shape.unbounded) {
                unknown(cls->templ->definition->location,"incomplete declaration-only array predicate");return false;
            }
        }
        for(const auto& [cls,shape]:unary_predicates_) {
            if(!step(UINT32_MAX))return false;
            if(!shape.partial||shape.kind==UnaryPredicateKind::None||!shape.alias_scope||
               (shape.alias_scope!=cls->owner&&shape.kind!=UnaryPredicateKind::Pointer&&shape.kind!=UnaryPredicateKind::Owner)) {
                unknown(UINT32_MAX,"unary predicate has no exact checked matching partial");return false;
            }
        }
        return true;
    }
    bool type_only_unary_concrete_alias(const Binding* binding) {
        const auto* ty=binding?binding->type:nullptr;
        const auto* cls=ty&&ty->kind==TypeKind::Class&&!ty->cv&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           f->argument_count!=1||!f->arguments||!binding->declared_in||binding->declared_in->kind!=ScopeKind::Namespace||
           !binding->entity||binding->entity->owner!=binding->declared_in||!same_type(ty,cls->type)||
           !cls->complete||!cls->empty||cls->members||cls->member_count||cls->dynamic||cls->polymorphic)return false;
        const auto it=unary_predicates_.find(f->pattern);
        if(it==unary_predicates_.end()||!it->second.partial||!cv_query_operand(f->arguments[0]))return false;
        const auto* arg=f->arguments[0]->canonical;
        bool value=false;
        switch(it->second.kind) {
        case UnaryPredicateKind::Const:
            value=arg->kind!=TypeKind::LValueReference&&arg->kind!=TypeKind::RValueReference&&(arg->cv&kConst);break;
        case UnaryPredicateKind::Lvalue:value=arg->kind==TypeKind::LValueReference;break;
        case UnaryPredicateKind::Rvalue:value=arg->kind==TypeKind::RValueReference;break;
        case UnaryPredicateKind::Pointer:value=arg->kind==TypeKind::Pointer&&!arg->cv;break;
        default:return false;
        }
        if(value?f->partial!=it->second.partial:f->partial!=nullptr)return false;
        if(!checked_inherited_predicate_value(cls,same_type_base(cls,value),value))return false;
        switch(it->second.kind) {
        case UnaryPredicateKind::Const:++out_.unary_const_checks;break;
        case UnaryPredicateKind::Lvalue:++out_.unary_lvalue_checks;break;
        case UnaryPredicateKind::Rvalue:++out_.unary_rvalue_checks;break;
        case UnaryPredicateKind::Pointer:++out_.unary_pointer_checks;break;
        default:return false;
        }
        ++out_.unary_type_concrete_checks;++out_.unary_type_value_checks;return true;
    }

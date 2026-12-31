// Exact declaration-only unary type predicate shapes. Inheritance serves
// only canonical bool member identity, never runtime object/ABI safety.
    enum class UnaryPredicateKind : uint8_t { None,Const,Lvalue,Rvalue,Pointer };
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
    bool type_only_unary_predicate(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class||list->parameters.size!=1)return false;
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
           !plain_name(bn)||bn->global||bn->components.size!=1)return false;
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
           h->count!=1||h->trailing_pack!=1||!h->parameters||
           !selector_type_head(wp,h->parameters[0],f->definition_parameters,0,false,
               h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr))return false;
        const auto* base=same_type_base(cls,partial);if(!base)return false;
        const auto* alias_scope=cls->owner;
        const auto* be=graph_.names.find(alias_scope,bn->last().identifier);
        // The actual pointer implementation lives in the immediate nested
        // namespace. Only absence of any local entry permits its enclosing
        // namespace's exact Boolean alias; a shadow never does.
        if(!be&&alias_scope->parent&&alias_scope->parent->kind==ScopeKind::Namespace) {
            alias_scope=alias_scope->parent;be=graph_.names.find(alias_scope,bn->last().identifier);
        }
        const auto* bb=be?be->type:nullptr;
        if(!bb||bb->kind!=BindingKind::TypeAlias||bb->aligned_alias||!bb->entity||bb->entity->kind!=EntityKind::Typedef||
           bb->declared_in!=alias_scope||bb->entity->owner!=alias_scope||!same_type(bb->type,base->type)||
           !same_type(bb->type,bb->entity->type))return false;
        const auto* entry=graph_.names.find(cls->owner,cls->name);const auto* tag=entry?entry->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||tag->declared_in!=cls->owner||tag->name!=cls->name)return false;
        if(partial) {
            const auto* primary=f->pattern;auto it=unary_predicates_.find(primary);
            if(!primary||tag->entity!=primary||it==unary_predicates_.end()||it->second.partial||
               f->argument_count!=1||!f->arguments)return false;
            const auto kind=unary_partial_kind(w->name->last().arguments[0],f->arguments[0],h->parameters[0],wp->name);
            if(kind==UnaryPredicateKind::None||it->second.alias_scope!=alias_scope||
               (alias_scope!=cls->owner&&kind!=UnaryPredicateKind::Pointer))return false;
            it->second.partial=cls;it->second.kind=kind;
        }else if(tag->entity!=cls||!unary_predicates_.emplace(cls,UnaryPredicate{nullptr,UnaryPredicateKind::None,alias_scope}).second)return false;
        if(!type_only_patterns_.insert(cls).second)return false;
        if(partial)++out_.unary_type_partial_checks;else ++out_.unary_type_primary_checks;
        return true;
    }
    bool audit_unary_predicates() {
        for(const auto& [cls,shape]:unary_predicates_) {
            if(!step(UINT32_MAX))return false;
            if(!shape.partial||shape.kind==UnaryPredicateKind::None||!shape.alias_scope||
               (shape.alias_scope!=cls->owner&&shape.kind!=UnaryPredicateKind::Pointer)) {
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

// Exact composition of already proved one-wrapper type transformations.
// This is type identity only, never a runtime pointer/reference/class rule.
    enum : unsigned { transform_const=1,transform_volatile=2,transform_lref=4,transform_rref=8,transform_pointer=16 };
    struct SimpleTransform { const Identifier* member=nullptr;unsigned wraps=0;bool other=false;const ClassEntity* pointer_partial=nullptr; };
    std::unordered_map<const ClassEntity*,SimpleTransform> simple_transforms_;
    std::unordered_map<const Binding*,const ClassEntity*> transform_forward_aliases_;
    struct CvComposition { const Identifier* member=nullptr;bool ref_first=false;const ClassEntity* outer=nullptr;const ClassEntity* inner=nullptr; };
    std::unordered_map<const ClassEntity*,CvComposition> cv_compositions_;
    struct CvConcrete {const Identifier* member;const Type* result;bool result_counted=false;};
    std::unordered_map<const Binding*,CvConcrete> cv_concrete_aliases_;
    // Called only AFTER existing one-wrapper source/semantic proof accepts.
    // This metadata never waives an older declaration check.
    void remember_simple_transform(const ClassEntity* cls,const ClassTemplateFacts* f,const Identifier* member,bool partial) {
        if(!partial){simple_transforms_.try_emplace(cls,SimpleTransform{member});return;}
        auto it=simple_transforms_.find(f->pattern);
        if(it==simple_transforms_.end())return;
        auto& meta=it->second;const auto* arg=f->arguments[0];unsigned bit=0;
        if(arg->kind==TypeKind::TemplateParameter&&arg->cv==kConst)bit=transform_const;
        else if(arg->kind==TypeKind::TemplateParameter&&arg->cv==kVolatile)bit=transform_volatile;
        else if(arg->kind==TypeKind::LValueReference)bit=transform_lref;
        else if(arg->kind==TypeKind::RValueReference)bit=transform_rref;
        else if(arg->kind==TypeKind::Pointer)bit=transform_pointer;
        if(!bit||(meta.wraps&bit)||meta.member!=member)meta.other=true;
        meta.wraps|=bit;
        if(bit==transform_pointer)meta.pointer_partial=cls;
    }
    void remember_transform_forward(const Binding* b,const ClassEntity* cls) {
        if(simple_transforms_.contains(cls)||cv_compositions_.contains(cls))transform_forward_aliases_.try_emplace(b,cls);
    }
    bool transform_mask(const ClassEntity* cls,unsigned mask) {
        const auto it=simple_transforms_.find(cls);
        return it!=simple_transforms_.end()&&!it->second.other&&it->second.wraps==mask;
    }
    const Identifier* transform_member(const ClassEntity* cls) {
        const auto simple=simple_transforms_.find(cls);
        if(simple!=simple_transforms_.end()&&!simple->second.other)return simple->second.member;
        const auto composed=cv_compositions_.find(cls);
        return composed==cv_compositions_.end()?nullptr:composed->second.member;
    }
    // Actual dependent member placeholder identity, exact selected class
    // template specialization and its sole canonical argument.
    const Type* dependent_member_argument(const Type* ty,const ClassEntity* cls,const Identifier* member) {
        if(!ty||ty->kind!=TypeKind::TemplateParameter||ty->cv||!ty->entity||
           ty->entity->kind!=EntityKind::TemplateParameter||!checked_type(ty)||
           !cls||!member)return nullptr;
        const auto* m=static_cast<const TemplateParameterEntity*>(ty->entity);
        if(m->name!=member||m->non_type||m->pack||m->template_template||!m->qualifier||!m->canonical||
           m->canonical->name!=member||!m->canonical->qualifier||
           !same_type(m->qualifier,m->canonical->qualifier))return nullptr;
        const auto* q=m->qualifier;
        const auto* inst=q->kind==TypeKind::Class&&!q->cv&&q->entity&&q->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(q->entity):nullptr;
        const auto* f=inst?inst->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||!f->dependent||f->partial||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           f->pattern!=cls||f->argument_count!=1||!f->arguments||!same_type(q,inst->type)||
           !f->arguments[0]||!checked_type(f->arguments[0]))return nullptr;
        return f->arguments[0];
    }
    const Type* transform_argument(const Type* ty,const ClassEntity* cls,const Identifier* member) {
        return member==transform_member(cls)?dependent_member_argument(ty,cls,member):nullptr;
    }
    const Name* transform_name(const TypeId* t) {
        return t&&t->specifiers.size==1&&t->specifiers[0].kind==DeclSpecKind::Name&&
            selector_empty_declarator(t->declarator)?t->specifiers[0].name:nullptr;
    }
    const ClassEntity* transform_named_class(const Name* n,const Scope* scope) {
        if(!n||n->global||!n->typename_keyword||n->components.size!=2)return nullptr;
        const auto& first=n->components[0];const auto& last=n->components[1];
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||
           first.arguments.size!=1||last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments)return nullptr;
        const auto* entry=graph_.names.find(scope,first.identifier);const auto* tag=entry?entry->tag:nullptr;
        const auto* cls=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        if(!cls||tag->declared_in!=scope||cls->owner!=scope||cls->name!=first.identifier||transform_member(cls)!=last.identifier)return nullptr;
        const auto* found=graph_.names.find(cls->scope,last.identifier);const auto* binding=found?found->type:nullptr;
        return binding&&binding->kind==BindingKind::TypeAlias&&!binding->aligned_alias&&binding->entity&&
            binding->entity->kind==EntityKind::Typedef&&binding->entity->owner==cls->scope&&
            binding->declared_in==cls->scope&&same_type(binding->type,binding->entity->type)?cls:nullptr;
    }
    const ClassEntity* transform_named_alias(const Name* n,const Scope* scope) {
        if(!n||n->global||n->components.size!=1||n->last().kind!=NameComponentKind::Identifier||
           n->last().template_keyword||!n->last().has_arguments||n->last().arguments.size!=1)return nullptr;
        const auto* entry=graph_.names.find(scope,n->last().identifier);const auto* b=entry?entry->type:nullptr;
        if(!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||
           b->entity->kind!=EntityKind::AliasTemplate||b->declared_in!=scope||b->entity->owner!=scope||
           !same_type(b->type,b->entity->type))return nullptr;
        const auto it=transform_forward_aliases_.find(b);
        return it==transform_forward_aliases_.end()?nullptr:it->second;
    }
    bool type_only_cv_composition(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||list->parameters.size!=1||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class)return false;
        const auto* wp=list->parameters[0];
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* w=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||w->has_base_clause||!w->bases.empty()||w->attributes||w->pack||
           !plain_name(w->name)||w->name->global||w->name->components.size!=1||w->members.size!=1||
           !w->members[0]||w->members[0]->kind!=DeclKind::Alias||!step(t.location)||!step(w->members[0]->location))return false;
        const auto& a=static_cast<const AliasDecl&>(*w->members[0]);
        const auto* b=a.declared;const auto* owner=b&&b->entity?b->entity->owner:nullptr;
        const auto* cls=owner&&owner->kind==ScopeKind::Class&&owner->entity&&owner->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(owner->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;const auto* h=f?f->head:nullptr;
        if(!cls||!f||!h||f->role!=TemplateRole::Template||f->definition!=w||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->partials||f->partial_positions||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||cls->scope!=owner||owner->entity!=cls||
           !f->definition_parameters||owner->parent!=f->definition_parameters||cls->name!=w->name->last().identifier||
           !cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||!checked_type(cls->type)||
           !cls->complete||!cls->empty||cls->anonymous||cls->dynamic||cls->polymorphic||cls->members||cls->member_count||
           cls->bases||cls->base_count||cls->user_declared_constructor||cls->has_conversion_functions||
           cls->dependent_bases||cls->inherits_constructors||cls->members_initialized||cls->pack||cls->packed||
           cls->may_alias||cls->alignment_request||h->count!=1||h->trailing_pack!=1||!h->parameters||
           !selector_type_head(wp,h->parameters[0],f->definition_parameters,0,false,
              h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr))return false;
        const auto* ce=graph_.names.find(cls->owner,cls->name);
        if(!ce||!ce->tag||!IsClassTemplate(ce->tag)||ce->tag->entity!=cls||ce->tag->declared_in!=cls->owner)return false;
        if(a.attributes||!a.name||!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||
           !b->entity||b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner||b->declared_in!=owner||
           !same_type(b->type,b->entity->type))return false;
        const auto* me=graph_.names.find(owner,a.name);if(!me||me->type!=b)return false;
        const auto* n=transform_name(a.type);
        const auto* scope=cls->owner;
        const ClassEntity* outer=nullptr;const ClassEntity* inner=nullptr;
        bool ref_first=false;
        if(n&&n->components.size==2) {
            outer=transform_named_class(n,scope);
            if(!transform_mask(outer,transform_const))return false;
            const auto& arg=n->components[0].arguments[0];
            if(arg.pack||arg.expression||!arg.type)return false;
            const auto* nested=transform_name(arg.type);
            inner=transform_named_class(nested,scope);
            if(!transform_mask(inner,transform_volatile)||
               !selector_written_type_arg(nested->components[0].arguments[0],wp->name))return false;
        }else {
            outer=transform_named_alias(n,scope);
            const auto it=cv_compositions_.find(outer);
            if(it==cv_compositions_.end()||it->second.ref_first)return false;
            const auto& arg=n->last().arguments[0];
            if(arg.pack||arg.expression||!arg.type)return false;
            const auto* nested=transform_name(arg.type);
            inner=transform_named_alias(nested,scope);
            if(!transform_mask(inner,transform_lref|transform_rref)||
               !selector_written_type_arg(nested->last().arguments[0],wp->name))return false;
            ref_first=true;
        }
        const auto* first=transform_argument(b->type,outer,transform_member(outer));
        const auto* second=transform_argument(first,inner,transform_member(inner));
        if(!same_type(second,h->parameters[0]->type)||!same_type(second,h->parameters[0]->canonical->type))return false;
        if(!cv_compositions_.emplace(cls,CvComposition{a.name,ref_first,outer,inner}).second||
           !type_only_patterns_.insert(cls).second)return false;
        ++out_.cv_composition_pattern_checks;return true;
    }
    bool type_only_cv_composed_forward(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||list->parameters.size!=1||TemplateConstraint(t)||!d||d->kind!=DeclKind::Alias)return false;
        const auto* wp=list->parameters[0];
        const auto& a=static_cast<const AliasDecl&>(*d);const auto* b=a.declared;
        if(!wp||a.attributes||!a.name||!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||
           b->entity->kind!=EntityKind::AliasTemplate||b->name!=a.name||!b->declared_in||
           b->declared_in->kind!=ScopeKind::Namespace||b->entity->owner!=b->declared_in||
           !same_type(b->type,b->entity->type))return false;
        const auto* ae=static_cast<const AliasTemplateEntity*>(b->entity);const auto* h=ae->head;
        const auto* entry=graph_.names.find(b->declared_in,a.name);
        if(!entry||entry->type!=b||!h||h->count!=1||h->trailing_pack!=1||!h->parameters||ae->discarded)return false;
        const auto* p=h->parameters[0];const auto* scope=p?p->owner:nullptr;
        if(!scope||scope->parent!=b->declared_in||!selector_type_head(wp,p,scope,0,false,
           h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr))return false;
        const auto* n=transform_name(a.type);
        const auto* cls=transform_named_class(n,b->declared_in);
        if(!cv_compositions_.contains(cls)||!selector_written_type_arg(n->components[0].arguments[0],wp->name)||
           !same_type(transform_argument(ae->type,cls,transform_member(cls)),p->type))return false;
        remember_transform_forward(b,cls);++out_.cv_composition_forward_checks;return true;
    }
    bool cv_query_operand(const Type* t) {
        if(!t||t->dependence==2||!checked_type(t))return false;
        if(t->kind==TypeKind::LValueReference||t->kind==TypeKind::RValueReference)t=t->element;
        if(!t||t->dependence==2||!checked_type(t))return false;
        if(t->kind==TypeKind::Pointer)t=t->element;
        if(!t||t->dependence==2||!checked_type(t))return false;
        if(t->kind==TypeKind::Fundamental)return true;
        const auto* cls=t->kind==TypeKind::Class&&t->entity&&t->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(t->entity):nullptr;
        return cls&&class_shapes_.contains(cls)&&same_type(t->unqualified,cls->type);
    }
    bool type_only_cv_concrete_alias(const Binding* binding) {
        const auto* ty=binding?binding->type:nullptr;
        const auto* cls=ty&&ty->kind==TypeKind::Class&&!ty->cv&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->argument_count!=1||!f->arguments||
           !binding->declared_in||binding->declared_in->kind!=ScopeKind::Namespace||!binding->entity||
           binding->entity->owner!=binding->declared_in||!same_type(ty,cls->type)||
           !cls->complete||!cls->empty||cls->members||cls->member_count||cls->bases||cls->base_count||
           cls->dynamic||cls->polymorphic||!cls->scope)return false;
        const auto it=cv_compositions_.find(f->pattern);
        if(it==cv_compositions_.end()||!cv_query_operand(f->arguments[0]))return false;
        const auto* expected=f->arguments[0];
        const auto is_ref=[](const Type* t){return t&&(t->kind==TypeKind::LValueReference||t->kind==TypeKind::RValueReference);};
        if(it->second.ref_first&&is_ref(expected))expected=expected->element;
        if(!is_ref(expected))expected=expected->unqualified;
        if(!expected||!checked_type(expected))return false;
        const auto* entry=graph_.names.find(cls->scope,it->second.member);const auto* b=entry?entry->type:nullptr;
        if(!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||b->entity->kind!=EntityKind::Typedef||
           b->entity->owner!=cls->scope||b->declared_in!=cls->scope||!same_type(b->type,b->entity->type)||
           !same_type(b->type,expected)||!cv_concrete_aliases_.emplace(binding,CvConcrete{it->second.member,expected}).second)return false;
        ++out_.cv_composition_concrete_checks;return true;
    }
    bool audit_cv_compositions() {
        // A later source declaration cannot silently extend any family
        // on which an earlier accepted composition depends.
        for(const auto& [cls,shape]:cv_compositions_) {
            if(!step(UINT32_MAX))return false;
            bool ok=false;
            if(shape.ref_first) {
                const auto outer=cv_compositions_.find(shape.outer);
                ok=outer!=cv_compositions_.end()&&!outer->second.ref_first&&
                    transform_mask(shape.inner,transform_lref|transform_rref);
            }else ok=transform_mask(shape.outer,transform_const)&&transform_mask(shape.inner,transform_volatile);
            if(!ok) {
                unknown(UINT32_MAX,"composed type transformation family differs from checked exact partials");return false;
            }
        }
        return true;
    }
    bool type_only_cv_result_alias(const AliasDecl& a) {
        // Only direct same-namespace checked concrete alias::member.
        // Inert pointer/reference type identity does not admit a use.
        if(cv_concrete_aliases_.empty())return false;
        const auto* b=a.declared;const auto* n=transform_name(a.type);
        if(a.attributes||!a.name||!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||
           b->entity->kind!=EntityKind::Typedef||!b->declared_in||b->declared_in->kind!=ScopeKind::Namespace||
           b->entity->owner!=b->declared_in||!plain_name(n)||n->global||n->components.size!=2)return false;
        const auto* e=graph_.names.find(b->declared_in,n->components[0].identifier);const auto* concrete=e?e->type:nullptr;
        auto it=cv_concrete_aliases_.find(concrete);
        if(it==cv_concrete_aliases_.end()||it->second.result_counted||it->second.member!=n->last().identifier||
           !binding_identity(b)||!same_type(b->type,it->second.result))return false;
        it->second.result_counted=true;++out_.cv_composition_result_checks;++out_.lookup_identity_checks;return true;
    }

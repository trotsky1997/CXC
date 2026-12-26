// Declaration-only bounded constant-template identity. Included in ScopeCheck.
// No additional value, object, function, address, or ABI rule is introduced.
    static bool unqualified_id(const Expr* expr,const Identifier* id) {
        const auto* e=bare(expr);
        if(!e||e->kind!=ExprKind::Id||!id)return false;
        const auto* n=static_cast<const IdExpr*>(e)->name;
        return plain_name(n)&&!n->global&&n->components.size==1&&n->last().identifier==id;
    }
    bool value_parameter_identity(const Type* t,const TemplateParameterEntity* p) {
        // Direct TemplateValue arguments are canonicalized to the positional
        // identity (class_templates.cpp). That positional entity deliberately
        // has no value_type; the actual named head parameter and its lexical
        // binding carry the bool type, verified by the caller. No expression
        // placeholder or argument's arbitrary value is accepted here.
        if(!t||!p||!p->canonical||!p->type||!p->value_type||
           t->kind!=TypeKind::TemplateParameter||!same_type(t,p->type)||
           !t->entity||t->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* q=static_cast<const TemplateParameterEntity*>(t->entity);
        const auto* positional=p->canonical;
        return positional->canonical==positional&&positional->non_type&&!positional->pack&&
               !positional->template_template&&positional->depth==p->depth&&positional->index==p->index&&
               same_type(t,positional->type)&&(q==p||q==positional)&&q->canonical==positional&&
               (q==positional||same_type(q->value_type,p->value_type));
    }
    // Analyzer::TemplateParameterName (sema/analyzer.cpp) obtains a
    // non-type parameter's name from its declarator-id, not its Type head
    // name field. Admit only this exact simple, directly named shape.
    static const Identifier* nttp_name(const TemplateParameter* p) {
        const auto* d=p&&p->kind==TemplateParameterKind::NonType?p->declarator:nullptr;
        if(!d||d->abstract||d->nested||!d->pointers.empty()||!d->suffixes.empty()||d->attributes||
           d->pack!=PackPosition::None||d->c_prototype_star||d->c_nested_type_attributes||
           !plain_name(d->name)||d->name->global||d->name->components.size!=1)return nullptr;
        return d->name->last().identifier;
    }
    bool inert_value_primary(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||list->parameters.size!=2||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class)return false;
        const auto* a=list->parameters[0];const auto* b=list->parameters[1];
        const auto* bname=nttp_name(b);
        if(!a||!b||a->kind!=TemplateParameterKind::Type||b->kind!=TemplateParameterKind::NonType||
           !a->name||!bname||a->name==bname||a->pack||b->pack||a->default_type||b->default_type||
           a->default_value||b->default_value)return false;
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* written=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!written||written->key!=TokenKind::KW_STRUCT||written->final||written->has_base_clause||!written->bases.empty()||
           written->attributes||written->pack||!plain_name(written->name)||written->name->global||
           written->name->components.size!=1||written->members.size!=5)return false;
        for(const auto* m:written->members)if(!m||!step(m->location))return false;
        // Exact real form: one static constexpr value, two aliases, one
        // conversion and one call operator. Their bodies are not admitted.
        if(written->members[0]->kind!=DeclKind::Simple||written->members[1]->kind!=DeclKind::Alias||
           written->members[2]->kind!=DeclKind::Alias)return false;
        const auto& value=static_cast<const SimpleDecl&>(*written->members[0]);
        const auto& value_type=static_cast<const AliasDecl&>(*written->members[1]);
        const auto& self=static_cast<const AliasDecl&>(*written->members[2]);
        if(value.attributes||value.decomposition||value.declarators.size!=1||value.specifiers.size!=3||
           value_type.attributes||self.attributes||!value_type.declared||!self.declared)return false;
        const auto& decl=value.declarators[0];const auto* varb=decl.declared;
        const auto* var=varb&&varb->entity&&varb->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(varb->entity):nullptr;
        const auto* owner=var?var->owner:nullptr;
        const auto* cls=owner&&owner->kind==ScopeKind::Class&&owner->entity&&owner->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(owner->entity):nullptr;
        const auto* facts=cls?cls->templ:nullptr;const auto* head=facts?facts->head:nullptr;
        if(!cls||!facts||!head||facts->role!=TemplateRole::Template||facts->definition!=written||
           facts->explicit_specialization||facts->explicit_instantiation||facts->extern_instantiation||facts->alias_stand_in||
           facts->partials||!cls->owner||cls->owner->kind!=ScopeKind::Namespace||cls->scope!=owner||
           cls->name!=written->name->last().identifier||!facts->definition_parameters||
           owner->parent!=facts->definition_parameters||facts->definition_parameters->kind!=ScopeKind::TemplateParameters||
           !cls->type||cls->type->entity!=cls||cls->type->kind!=TypeKind::Class||!checked_type(cls->type)||
           !cls->complete||cls->anonymous||!cls->empty||cls->dynamic||cls->polymorphic||cls->members||cls->member_count||
           cls->bases||cls->base_count||cls->user_declared_constructor||cls->dependent_bases||cls->inherits_constructors||
           cls->pack||cls->packed||cls->may_alias||cls->alignment_request||head->count!=2||head->trailing_pack!=2||!head->parameters)return false;
        const auto* ta=head->parameters[0];const auto* vb=head->parameters[1];
        for(unsigned i=0;i<2;++i)if((head->defaults&&head->defaults[i])||(head->default_values&&head->default_values[i]))return false;
        if(!ta||!vb||ta->non_type||!vb->non_type||ta->template_template||vb->template_template||ta->pack||vb->pack||
           ta->name!=a->name||vb->name!=bname||ta->index!=0||vb->index!=1||!ta->type||
           ta->type->kind!=TypeKind::TemplateParameter||!same_type(vb->value_type,ta->type))return false;
        const auto* ae=graph_.names.find(facts->definition_parameters,a->name);
        const auto* be=graph_.names.find(facts->definition_parameters,bname);
        const auto* bb=be?be->value:nullptr;
        if(!ae||!ae->type||!same_type(ae->type->type,ta->type)||!bb||bb->kind!=BindingKind::TemplateValue||
           !bb->entity||bb->entity->kind!=EntityKind::TemplateParameter||
           static_cast<const TemplateParameterEntity*>(bb->entity)->canonical!=vb->canonical||!same_type(bb->type,ta->type))return false;
        const auto* ce=graph_.names.find(cls->owner,cls->name);
        if(!ce||!ce->tag||!IsClassTemplate(ce->tag)||ce->tag->entity!=cls||ce->tag->declared_in!=cls->owner)return false;
        // Exact direct V initializer. Dependent expressions may not have a
        // published value until substitution; the unique scoped TemplateValue
        // binding above is still real. If facts exist, they must agree.
        const auto* expr=initializer(decl.initializer);const auto* id=bare(expr);
        if(!decl.initializer||decl.initializer->kind!=InitializerKind::Assign||!unqualified_id(id,bname)||
           (id->facts&&id->facts->entity!=bb->entity)||!var->is_static||!var->is_constexpr||var->member||
           var->is_thread_local||var->is_extern||var->alignment_request||!var->type||var->type->cv!=kConst||
           !same_type(var->type->unqualified,ta->type)||varb->declared_in!=owner||!same_type(varb->type,var->type)||
           !var->name||var->name==bname||var->name==a->name)return false;
        const auto* ve=graph_.names.find(owner,var->name);
        if(!ve||ve->value!=varb||graph_.names.find(owner,bname)||graph_.names.find(owner,a->name))return false;
        const auto exact_alias=[&](const AliasDecl& alias,const Type* target) {
            const auto* x=alias.declared;
            const auto* entry=alias.name?graph_.names.find(owner,alias.name):nullptr;
            return entry&&entry->type==x&&x->kind==BindingKind::TypeAlias&&!x->aligned_alias&&x->entity&&
                x->entity->kind==EntityKind::Typedef&&x->entity->owner==owner&&x->declared_in==owner&&
                same_type(x->type,x->entity->type)&&same_type(x->type,target);
        };
        if(!exact_alias(value_type,ta->type)||!exact_alias(self,cls->type))return false;
        const auto member=[&](const Decl* m,bool conversion) {
            const Binding* binding=nullptr;const FunctionBody* body=nullptr;const Name* name=nullptr;
            if(m->kind==DeclKind::Function) {
                const auto& f=static_cast<const FunctionDecl&>(*m);if(f.attributes)return false;
                binding=f.declared;body=&f.body;name=f.declarator?f.declarator->name:nullptr;
            } else if(conversion&&m->kind==DeclKind::SpecialMember) {
                const auto& f=static_cast<const SpecialMemberDecl&>(*m);if(f.attributes||f.initializer||!f.definition)return false;
                binding=f.declared;body=&f.body;name=f.name;
            } else return false;
            if(!name||name->global||name->dependent_qualifier||name->components.size!=1||
               name->last().has_arguments||name->last().template_keyword||
               (conversion?name->last().kind!=NameComponentKind::Conversion:
                 name->last().kind!=NameComponentKind::Operator||name->last().op!=TokenKind::OP_LPAREN))return false;
            const auto* f=function(binding);
            const auto* sig=f&&f->type?f->type->canonical:nullptr;
            if(!f||!f->member||f->is_static||f->is_virtual||f->constructor||f->destructor||f->conversion!=conversion||
               !f->is_constexpr||f->is_consteval||f->templated||f->owner!=owner||f->definition_demanded||
               !sig||sig->kind!=TypeKind::Function||sig->param_count||sig->variadic||sig->function_cv!=kConst||
               !same_type(sig->element,ta->type)||!body||!body->body||body->try_block||body->ctor_initializer||body->reserved_call||
               body->body->items.size!=1)return false;
            const auto* st=body->body->items[0];
            if(!st||st->kind!=StmtKind::Return)return false;
            const auto* e=bare(static_cast<const ValueStmt*>(st)->value);
            return unqualified_id(e,var->name)&&(!e->facts||e->facts->entity==var);
        };
        if(!member(written->members[3],true)||!member(written->members[4],false))return false;
        if(!inert_value_patterns_.insert(cls).second)return false;
        ++out_.inert_value_primary_checks;return true;
    }
    bool inert_value_alias_template(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||list->parameters.size!=1||TemplateConstraint(t)||!d||d->kind!=DeclKind::Alias)return false;
        const auto* wp=list->parameters[0];const auto& alias=static_cast<const AliasDecl&>(*d);
        const auto* wpname=nttp_name(wp);
        const auto* b=alias.declared;
        if(!wp||wp->kind!=TemplateParameterKind::NonType||!wpname||wp->pack||wp->default_value||
           alias.attributes||!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->entity||
           b->entity->kind!=EntityKind::AliasTemplate||!b->declared_in||b->declared_in->kind!=ScopeKind::Namespace||
           b->entity->owner!=b->declared_in||!same_type(b->type,b->entity->type))return false;
        const auto* a=static_cast<const AliasTemplateEntity*>(b->entity);const auto* h=a->head;
        const auto* entry=graph_.names.find(b->declared_in,alias.name);
        if(!entry||entry->type!=b||!h||h->count!=1||h->trailing_pack!=1||!h->parameters||a->discarded||
           (h->defaults&&h->defaults[0])||(h->default_values&&h->default_values[0]))return false;
        const auto* param=h->parameters[0];
        if(!param||!param->non_type||param->pack||param->template_template||param->name!=wpname||
           !param->value_type||param->value_type->kind!=TypeKind::Fundamental||param->value_type->fundamental!=FundamentalType::Bool||param->value_type->cv)return false;
        const auto* ps=param->owner;
        const auto* pe=ps&&ps->kind==ScopeKind::TemplateParameters?graph_.names.find(ps,wpname):nullptr;
        const auto* pb=pe?pe->value:nullptr;
        if(!ps||ps->parent!=b->declared_in||!pb||pb->kind!=BindingKind::TemplateValue||
           pb->entity!=param||pb->declared_in!=ps||param->index!=0||!same_type(pb->type,param->value_type))return false;
        // Establish the written selected primary and direct V forwarding.
        // The semantic canonical argument alone cannot establish its lexical
        // origin: position identities are shared by unrelated template heads.
        if(!alias.type||alias.type->specifiers.size!=1||alias.type->specifiers[0].kind!=DeclSpecKind::Name)return false;
        const auto* n=alias.type->specifiers[0].name;const auto* ad=alias.type->declarator;
        if(!n||n->global||n->dependent_qualifier||n->components.size!=1||
           n->last().kind!=NameComponentKind::Identifier||n->last().template_keyword||
           !n->last().has_arguments||n->last().arguments.size!=2||
           (ad&&(!ad->abstract||ad->name||ad->nested||!ad->pointers.empty()||!ad->suffixes.empty()||ad->attributes||
                 ad->pack!=PackPosition::None||ad->c_prototype_star||ad->c_nested_type_attributes)))return false;
        const auto& first=n->last().arguments[0];const auto& second=n->last().arguments[1];
        if(first.pack||first.expression||!first.type||first.type->specifiers.size!=1||
           first.type->specifiers[0].kind!=DeclSpecKind::Keyword||first.type->specifiers[0].keyword!=TokenKind::KW_BOOL||
           second.pack||second.type||!unqualified_id(second.expression,wpname))return false;
        const auto* ty=b->type;const auto* inst=ty&&ty->kind==TypeKind::Class&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        const auto* f=inst?inst->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||!inert_value_patterns_.contains(f->pattern)||f->partial||
           f->argument_count!=2||!f->arguments||!same_type(f->arguments[0],param->value_type)||
           !value_parameter_identity(f->arguments[1],param))return false;
        const auto* primary=f->pattern;
        const auto* selected=graph_.names.find(b->declared_in,n->last().identifier);
        if(primary->name!=n->last().identifier||primary->owner!=b->declared_in||!selected||!selected->tag||
           !IsClassTemplate(selected->tag)||selected->tag->entity!=primary||selected->tag->declared_in!=b->declared_in)return false;
        checked_boolean_aliases_.try_emplace(b,primary);
        ++out_.inert_value_alias_template_checks;return true;
    }
    bool inert_boolean_value_alias(const Binding* b) {
        const auto* t=b?b->type:nullptr;
        const auto* cls=t&&t->kind==TypeKind::Class&&!t->cv&&t->entity&&t->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(t->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->partial||f->explicit_specialization||
           !inert_value_patterns_.contains(f->pattern)||f->argument_count!=2||!f->arguments||
           !b->declared_in||b->declared_in->kind!=ScopeKind::Namespace||b->entity->owner!=b->declared_in||
           !same_type(t,cls->type))return false;
        const auto* arg=f->arguments[0];const auto* v=f->arguments[1];
        if(!arg||arg->kind!=TypeKind::Fundamental||arg->fundamental!=FundamentalType::Bool||arg->cv||
           !v||v->kind!=TypeKind::Value||v->entity||v->bound>1||!same_type(v->element,arg)||!checked_type(v))return false;
        ++out_.inert_boolean_value_alias_checks;return true;
    }

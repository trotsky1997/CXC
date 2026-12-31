// SPDX-License-Identifier: Apache-2.0
// Same-type comparators bind both operands as const references. The
// transparent specialization must retain the same direction and operator
// in its trailing result as well as its actual return expression.
    bool callable_compare(const TemplateDecl& t,const Scope* owner,const ClassSpecifier& w) {
        using K=TokenKind;
        if(w.members.size!=1||!w.members[0]||w.members[0]->kind!=DeclKind::Function||
           t.parameters->parameters.size!=1||!t.parameters->parameters[0]||
           !selector_void_default(t.parameters->parameters[0]->default_type))return false;
        const auto* c=inert_record_primary(t,owner,&w,1,false,K::KW_STRUCT,false,nullptr,false,false,CallableRecord::VoidDefault);
        if(!c||!c->empty||c->members||c->destructor||c->user_declared_constructor||
           !isolated_at(owner,c->templ->head->ordinal))return false;
        const auto& d=static_cast<const FunctionDecl&>(*w.members[0]);
        const auto* f=function(d.declared);
        if(!algorithm_method(d,c,false,false)||!search_word(d.specifiers[1],K::KW_BOOL)||
           f->nothrow||f->exception_spec||f->type->param_count!=2||f->parameters->has_defaults||
           f->default_arguments||!pair_bool(f->type->element)||d.body.body->items.size!=1||
           f->scope->children->bindings||f->scope->children->children)return false;
        const auto* p=c->templ->head->parameters[0];
        const auto* b=f->scope->bindings;
        const Identifier* id[2]={};
        for(unsigned i=0;i<2;++i) {
            const auto* x=f->parameters->parameters[i];
            const auto* type=f->type->params[i];
            if(!x||x->default_argument||x->explicit_object||x->specifiers.size!=2||
               !search_word(x->specifiers[0],K::KW_CONST)||!view_named(x->specifiers[1],p->name)||
               !cast_reference_declarator(x->declarator,K::OP_AMP,false,false)||!checked_type(type)||
               type->kind!=TypeKind::LValueReference||type->cv||!checked_type(type->element)||
               type->element->cv!=kConst||!same_type(type->element->unqualified,p->type))return false;
            id[i]=x->declarator->name->last().identifier;
            if(!exchange_parameter(f->scope,b,id[i],type)||id[i]==p->name)return false;
            b=b->next;
        }
        const auto* ret=inert_return(d.body.body->items[0]);
        const unsigned role=iterator_binary(ret,K::OP_LT)?0u:1u;
        const auto* cmp=iterator_binary(ret,role?K::OP_EQ:K::OP_LT);
        if(b||!cmp||!iterator_id(cmp->left,id[0])||!iterator_id(cmp->right,id[1])||
           callable_.primary[role])return false;
        callable_.primary[role]=c;
        callable_.owner=owner;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool callable_transparent(const TemplateDecl& t,const Scope* owner,const ClassSpecifier& w) {
        if(!callable_.owner||!w.name||w.name->global||w.name->typename_keyword||w.name->dependent_qualifier||
           w.name->components.size!=1||!invoke_component(w.name->last(),1)||w.key!=TokenKind::KW_STRUCT||
           w.members.size!=2||!w.members[0]||w.members[0]->kind!=DeclKind::Alias||w.final||w.pack||w.storage||
           w.has_base_clause||!w.bases.empty()||w.attributes||!w.members[1]||w.members[1]->kind!=DeclKind::Template)
            return false;
        const auto& n=w.name->last();
        const auto& arg=n.arguments[0];
        const auto& a=static_cast<const AliasDecl&>(*w.members[0]);
        const auto* alias=a.declared;
        if(!selector_void_default(arg.type)||arg.pack||arg.expression||!a.name||a.attributes||
           !alias||alias->kind!=BindingKind::TypeAlias||alias->name!=a.name||alias->aligned_alias||
           alias->introduced_by_using||alias->access!=Access::Public||!alias->type||!IsVoid(alias->type)||
           alias->type->cv||!selector_void_default(a.type)||!binding_identity(alias)||
           !alias->entity||alias->entity->kind!=EntityKind::Typedef||alias->entity->owner!=alias->declared_in||
           !same_type(alias->type,alias->entity->type))return false;
        const auto* entry=graph_.names.find(owner,n.identifier);
        const unsigned role=callable_.primary[0]&&callable_.primary[0]->name==n.identifier?0:1;
        const auto* primary=callable_.primary[role];
        if(!primary||callable_.transparent[role]||!entry||!entry->tag||entry->tag->entity!=primary||
           entry->tag!=entry->type||entry->value||!step(t.location))return false;
        const auto* c=analyzer_.existing_unary_class_specialization(primary,alias->type);
        const auto* f=c?c->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||!f->explicit_specialization||f->pattern!=primary||
           f->head||f->definition||f->definition_parameters||f->dependent||f->dependent_repeats||
           f->specialization_location!=n.location||!f->binding||!f->binding->hidden||
           f->binding->entity!=c||!same_type(f->binding->type,c->type)||
           f->definition_state!=FactState::Done||f->primary_arguments||f->argument_count!=1||!f->arguments||
           !same_type(f->arguments[0],alias->type)||f->explicit_instantiation||f->extern_instantiation||
           f->alias_stand_in||f->partial||c->owner!=owner||c->key!=w.key||c->name!=n.identifier||
           !c->complete||!c->empty||!c->scope||c->scope->parent!=owner||c->scope->entity!=c||
           c->scope->directives||c->user_declared_constructor||c->dynamic||c->polymorphic||c->members||
           c->bases||c->layout!=FactState::NotStarted||alias->declared_in!=c->scope||
           !c->destructor||!c->destructor->trivial||!c->destructor->implicit||c->destructor->used||
           c->destructor->definition_demanded)return false;
        const auto& m=static_cast<const TemplateDecl&>(*w.members[1]);
        if(!m.parameters||TemplateConstraint(m)||!m.declaration||m.declaration->kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(*m.declaration);
        if(!algorithm_method(d,c,false,true,true)||!callable_forwarding(m,d,owner,role))return false;
        callable_.transparent[role]=c;
        callable_.claims|=1u<<role;
        ++out_.lookup_identity_checks;
        return true;
    }

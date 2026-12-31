// SPDX-License-Identifier: Apache-2.0
// A default may be on a declaration and absent from a later definition.
// Keep the original head (including its point of lookup) and the local
// parameters of the definition distinct; the latter can be renamed.
    bool stream_paired_primary(const ClassEntity* c) {
        const auto* f=c->templ;
        const auto* w=f->definition;
        const auto* body=f->definition_parameters;
        const auto* home=c->owner;
        const auto* h=f->head;
        if(!w||!body||!c->scope||!c->complete||(h->count!=2&&h->count!=3)||!h->parameters||!h->parameters[0]||
           f->definition_state!=FactState::NotStarted||w->key!=c->key||w->attributes||w->pack||w->storage||
           c->pack||c->packed||c->may_alias||c->alignment_request||!plain_name(w->name)||
           w->name->qualified()||w->name->typename_keyword||!invoke_component(w->name->last(),0)||
           !invoke_tag(c,home,w->name->last())||body==h->parameters[0]->owner||
           body->parent!=home||body->kind!=ScopeKind::TemplateParameters||body->directives||
           c->scope->parent!=body||c->scope->kind!=ScopeKind::Class||c->scope->entity!=c||
           !isolated_at(home,f->definition_ordinal))return false;
        const auto* slot=graph_.names.find(home,c->name);
        const auto* tag=slot?slot->tag:nullptr;
        return tag&&slot->type==tag&&!slot->value&&!slot->functions&&tag->ordinal&&
               tag->ordinal<f->definition_ordinal&&tag->entity==c&&tag->declared_in==home;
    }
    bool stream_local_head(const TemplateDecl& t,const ClassEntity* c,const Binding* (&locals)[3]) {
        const auto* scope=c->templ->definition_parameters;
        const auto* h=c->templ->head;
        const auto point=c->templ->definition_ordinal;
        const auto* b=scope->bindings;
        const auto* tag=graph_.names.find(c->owner,c->name)->tag;
        unsigned previous=tag->ordinal;
        for(unsigned i=0;i<h->count;++i,b=b->next) {
            const auto* p=h->parameters[i];
            const auto* w=t.parameters->parameters[i];
            if(!p||!b||!b->entity||b->entity->kind!=EntityKind::TemplateParameter||!w||!w->name||
               (w->key!=TokenKind::KW_CLASS&&w->key!=TokenKind::KW_TYPENAME)||w->parameters||
               w->declarator||!w->specifiers.empty()||b->kind!=BindingKind::Type||b->name!=w->name||
               b->declared_in!=scope||b->ordinal<=previous||b->ordinal>point||b->hidden||b->invisible||
               b->introduced_by_using)return false;
            const auto* local=static_cast<const TemplateParameterEntity*>(b->entity);
            const auto* slot=graph_.names.find(scope,w->name);
            if(!slot||slot->type!=b||slot->tag||slot->functions||slot->value||
               !selector_type_head(w,local,scope,i,false,nullptr,nullptr)||local->depth||local->owner!=scope||
               local==p||local->canonical!=p->canonical||!same_type(local->type,p->type)||
               !same_type(b->type,p->type)||graph_.names.find(c->scope,b->name))return false;
            locals[i]=b;
            previous=b->ordinal;
        }
        return b&&!b->next&&b->name==c->name&&b->kind==BindingKind::Type&&b->ordinal==tag->ordinal&&
            b->entity==c&&!b->hidden&&!b->invisible&&!b->introduced_by_using&&same_type(b->type,c->type);
    }
    // A type-only projection has two public aliases of the local
    // parameters and optionally one of the allocator. Dependent
    // members refer to the same policy, in the order of its checked
    // narrow character declarations.
    bool stream_projection_aliases(const ClassSpecifier& w,const ClassEntity* c,const Binding* const (&locals)[3]) {
        const auto& m=w.members;
        const auto arity=c->templ->head->count;
        if((m.size!=arity+1&&m.size!=arity+4)||!m[0]||m[0]->kind!=DeclKind::Access||
           static_cast<const AccessDecl*>(m[0])->access!=TokenKind::KW_PUBLIC)return false;
        auto* next=c->scope->bindings;
        const auto* narrow=units_.narrow;
        const Binding* expected[3]{};
        if(m.size==arity+4) {
            if(!narrow||!narrow->templ||narrow->templ->pattern!=streams_.policy[0].primary||!narrow->scope||!narrow->bases||
               !narrow->bases->base||narrow->bases->base->kind!=EntityKind::Class||!narrow->scope->bindings)
                return false;
            const auto* core=static_cast<const ClassEntity*>(narrow->bases->base);
            if(!unit_serviced_.contains(core)||!core->scope||!core->scope->bindings)return false;
            expected[0]=core->scope->bindings->next;
            expected[2]=narrow->scope->bindings->next;
            expected[1]=expected[2]?expected[2]->next:nullptr;
        }
        for(unsigned i=0;i<m.size-1;++i) {
            const auto* b=unit_alias(m[1+i],c);
            if(!b||next!=b||!checked_type(b->type)||!step(m[1+i]->location))return false;
            next=b->next;
            const auto* n=invocation_name(static_cast<const AliasDecl*>(m[1+i])->type);
            if(i<2||(arity==3&&i+2==m.size)) {
                const auto* role=locals[i<2?i:2];
                if(!expected_param_name(n,role->name)||!same_type(b->type,role->type))return false;
                continue;
            }
            const auto* member=expected[i-2];
            if(!member||member->kind!=BindingKind::TypeAlias||!n||!n->typename_keyword||n->global||
               n->dependent_qualifier||n->components.size!=2||!invoke_component(n->components[0],0)||
               !invoke_component(n->last(),0)||n->components[0].identifier!=locals[1]->name||
               n->last().identifier!=member->name||b->type->kind!=TypeKind::TemplateParameter||
               b->type->cv||!b->type->entity||b->type->entity->kind!=EntityKind::TemplateParameter)return false;
            const auto* q=static_cast<const TemplateParameterEntity*>(b->type->entity);
            if(q->name!=member->name||q->non_type||q->pack||q->expression||q->template_template||
               !q->canonical||q->canonical->name!=q->name||!same_type(q->qualifier,locals[1]->type)||
               !same_type(q->canonical->qualifier,locals[1]->type))return false;
        }
        return !next;
    }
    bool stream_projection_definition(const TemplateDecl& t,const Scope* owner) {
        if(streams_.heads.empty()||!owner||!t.parameters||
           (t.parameters->parameters.size!=2&&t.parameters->parameters.size!=3)||
           t.kind!=DeclKind::Template||TemplateConstraint(t)||!t.declaration||t.declaration->kind!=DeclKind::Class)
            return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(!w||!plain_name(w->name)||w->name->qualified())return false;
        const auto* slot=graph_.names.find(owner,w->name->last().identifier);
        if(!slot||slot->type!=slot->tag||!slot->tag||!slot->tag->entity||slot->tag->entity->kind!=EntityKind::Class)
            return false;
        const auto* c=static_cast<const ClassEntity*>(slot->tag->entity);
        const auto it=streams_.heads.find(c);
        if(it==streams_.heads.end()||it->second.projection||c->owner!=owner||
           c->templ->definition!=w||c->templ->head->count!=t.parameters->parameters.size||
           !stream_paired_primary(c))return false;
        const Binding* locals[3]{};
        if(!stream_local_head(t,c,locals)||w->has_base_clause||!w->bases.empty()||w->final||
           c->scope->directives||c->members||c->member_count||c->bases||c->base_count||c->dynamic||
           c->polymorphic||c->user_declared_constructor||c->has_conversion_functions||c->members_initialized||
           c->inherits_constructors||c->dependent_bases||!stream_projection_aliases(*w,c,locals))return false;
        it->second.projection=true;
        ++out_.lookup_identity_checks;
        return true;
    }

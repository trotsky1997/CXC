// SPDX-License-Identifier: Apache-2.0
// An ordinal, scoped dispatch enum is admissible only with the complete
// three-way predicate family. It is never entered into the runtime enum
// tables. The tests, returned calls and actual template arguments use the
// same three distinct enumerator identities.
    bool algorithm_modes(const EnumDecl& declaration,const Scope* owner) {
        if(alg_.next!=Algorithm::Modes||owner!=access_.detail||!tag_mode(owner))return false;
        const auto* spec=declaration.enum_specifier;
        if(!spec||!spec->has_body||!spec->scoped||spec->underlying||!plain_name(spec->name)||
           spec->name->qualified()||spec->attributes||spec->enumerators.size!=3)return false;
        const auto* name=spec->name->last().identifier;
        const auto* e=graph_.names.find(owner,name);
        const auto* b=e?e->tag:nullptr;
        if(!b||e->type!=b||e->value||!b->scoped||b->kind!=BindingKind::Type||b->introduced_by_using||
           b->declared_in!=owner||b->name!=name||!b->entity||b->entity->kind!=EntityKind::Enum||
           !binding_identity(b)||!isolated_at(owner,b->ordinal))return false;
        const auto* en=static_cast<const EnumEntity*>(b->entity);
        uint64_t size=0,align=0;
        if(en->definition!=spec||en->owner!=owner||!en->defined||!en->scoped||!en->fixed||
           en->negative||en->definition_active||en->templ||en->name!=name||!en->scope||en->scope->parent!=owner||
           !checked_type(en->type)||en->type->kind!=TypeKind::Enum||en->type->entity!=en||en->type->cv||
           en->type->dependence==2||en->type->target!=target_model::Target::Linux||!int32(en->underlying)||
           en->underlying->cv||!analyzer_.object_layout(en->type,size,align)||size!=4||align!=4)return false;
        const auto* actual=en->scope->bindings;
        for(unsigned i=0;i<3;++i) {
            const auto& written=spec->enumerators[i];
            const auto* slot=written.name?graph_.names.find(en->scope,written.name):nullptr;
            if(!step(written.location)||written.value||!slot||!actual||actual!=slot->value||
               actual->kind!=BindingKind::Enumerator||actual->declaration!=b||actual->declared_in!=en->scope||
               actual->name!=written.name||!actual->entity||actual->entity->kind!=EntityKind::Enumerator||
               !binding_identity(actual))return false;
            const auto* v=static_cast<const EnumeratorEntity*>(actual->entity);
            if(v->enumeration!=en||v->owner!=en->scope||v->name!=written.name||v->argument||
               v->value_dependent||v->extended_value||v->value.bits!=i||!same_type(v->type,en->type)||
               !same_type(v->value.type,en->type))return false;
            actual=actual->next;
        }
        if(actual)return false;
        alg_.modes=en;
        ++alg_.next;
        ++out_.enum_declaration_checks;
        out_.enum_enumerator_checks+=3;
        return true;
    }
    const ClassEntity* algorithm_test(const TemplateDecl& t,const ClassSpecifier* w) {
        const auto* owner=access_.detail;
        if(!w||!plain_name(w->name)||w->name->qualified()||w->key!=TokenKind::KW_STRUCT||w->attributes||
           w->storage||w->pack||w->final||w->has_base_clause||!w->bases.empty()||w->members.size!=1||
           t.parameters->parameters.size!=1)return nullptr;
        const auto* e=graph_.names.find(owner,w->name->last().identifier);
        const auto* b=e?e->tag:nullptr;
        if(!b||e->type!=b||e->value||!IsClassTemplate(b)||b->introduced_by_using||b->declared_in!=owner||
           !b->entity||b->entity->kind!=EntityKind::Class||!binding_identity(b))return nullptr;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        const auto* cf=c->templ;
        const auto* h=cf?cf->head:nullptr;
        if(!h||h->count!=1||h->trailing_pack!=1||!h->parameters||!h->parameters[0]||
           h->argument_defaults||(h->defaults&&h->defaults[0])||(h->default_values&&h->default_values[0])||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h)||cf->role!=TemplateRole::Template||
           cf->definition!=w||cf->definition_state!=FactState::NotStarted||!cf->definition_parameters||
           cf->definition_parameters->parent!=owner||cf->partials||cf->partial_positions||cf->partial||
           cf->explicit_specialization||cf->explicit_instantiation||cf->extern_instantiation||cf->pattern||
           c->name!=b->name||c->owner!=owner||c->key!=w->key||!c->scope||c->scope->entity!=c||
           c->scope->parent!=cf->definition_parameters||c->scope->directives||!c->complete||c->members||
           c->member_count||c->dynamic||c->polymorphic||c->has_conversion_functions||c->bases||c->destructor||
           c->user_declared_constructor||c->pack||c->packed||c->alignment_request||
           c->layout!=FactState::NotStarted)return nullptr;
        const auto* q=t.parameters->parameters[0];
        const auto* p=h->parameters[0];
        if(!q||q->kind!=TemplateParameterKind::NonType||q->pack||q->default_value||q->default_type||
           !p->name||p->name!=nttp_name(q)||q->specifiers.size!=1||!view_named(q->specifiers[0],alg_.modes->name)||
           !p->non_type||p->pack||p->template_template||p->index||p->owner!=cf->definition_parameters||
           !same_type(p->value_type,alg_.modes->type)||!p->canonical||!same_type(p->type,p->canonical->type)||
           !element_lookup(p->owner,owner,alg_.modes->name,q->location,h->ordinal))return nullptr;
        const auto* entry=graph_.names.find(p->owner,p->name);
        const auto* value=entry?entry->value:nullptr;
        if(!value||value->kind!=BindingKind::TemplateValue||value->entity!=p||value->declared_in!=p->owner||
           !same_type(value->type,p->value_type))return nullptr;
        alg_.test=c;
        return c;
    }
    bool algorithm_enumerator(const Expr* expr,const Scope* scope,unsigned i,unsigned limit,bool direct) {
        const auto* n=expected_id(expr);
        const auto* en=alg_.modes;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=2+unsigned(direct)||
           !invoke_component(n->components[direct],0)||n->components[direct].identifier!=en->name||
           !invoke_component(n->last(),0)||n->last().identifier!=en->definition->enumerators[i].name)return false;
        if(direct)return invoke_namespace(scope,n->components[0],limit)==access_.detail;
        return element_lookup(scope,access_.detail,en->name,n->location,limit);
    }
    bool algorithm_branches(const RangeOperation& op,const Stmt* tail) {
        const auto* p=alg_.test->templ->head->parameters[0];
        if(!element_lookup(op.block,p->owner,p->name,op.f->definition_location-1,op.head->ordinal))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* cond=algorithm_if(tail);
            const auto* compare=cond?iterator_binary(cond->condition.expression,TokenKind::OP_EQ):nullptr;
            if(!compare||!iterator_id(compare->left,p->name))return false;
            const unsigned mode=algorithm_enumerator(compare->right,op.block,0,op.head->ordinal,false)?0:1;
            if((mode&&!algorithm_enumerator(compare->right,op.block,1,op.head->ordinal,false))||
               !algorithm_target(op,inert_return(cond->then_branch),3+mode))return false;
            tail=cond->else_branch;
        }
        return algorithm_target(op,inert_return(tail),5);
    }

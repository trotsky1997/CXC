// SPDX-License-Identifier: Apache-2.0
// Association between a constrained alias, its type constraint, and the
// analyzer's stand-in type. Any request outside the checked declarations
// changes either the request count, the cache keys or the demand graph.
    bool access_constrained(const TemplateDecl& t,const AliasTemplateEntity* a) {
        const auto* h=a->head;
        const auto* p=h->parameters[0];
        const auto* q=NativeStrictTemplateAudit::dormant_condition(analyzer_,h);
        if(!q||q->head!=h||q->parameters!=p->owner||q->definition||q->trailing||q->prototype||
           q->this_type||q->normalized||q->normalization_state!=FactState::NotStarted||
           q->type_constraint_count!=1||!q->type_constraints||q->type_constraints[0].index||
           h->trailing_pack!=1||h->argument_defaults||(h->defaults&&h->defaults[0])||
           (h->default_values&&h->default_values[0])||TemplateConstraint(t)||t.parameters->parameters.size!=1)return false;
        const auto* w=t.parameters->parameters[0];
        const auto* n=q->type_constraints[0].name;
        if(!w||w->kind!=TemplateParameterKind::ConstrainedType||w->specifiers.size!=1||w->default_type||
           w->specifiers[0].kind!=DeclSpecKind::Name||w->specifiers[0].name!=n||w->pack||!w->name||
           w->default_value||w->declarator||w->parameters||p->index||p->name!=w->name||!p->owner||
           p->owner->parent!=a->owner||p->owner->kind!=ScopeKind::TemplateParameters||p->owner->directives||
           p->non_type||p->pack||p->template_template||!p->canonical||p->canonical->canonical!=p->canonical||
           !checked_type(p->type)||p->type->kind!=TypeKind::TemplateParameter||p->type->cv||
           !same_type(p->canonical->type,p->type)||!expected_param_name(n,access_.rules[1]->name)||
           graph_.names.find(p->owner,n->last().identifier))return false;
        const auto* e=graph_.names.find(p->owner,p->name);
        return e&&e->type&&e->type->entity==p&&e->type->declared_in==p->owner&&same_type(e->type->type,p->type)&&
            local_concept(a->owner,n->last().identifier)==access_.rules[1]&&concepts_.identities.insert(q).second;
    }
    bool endpoint_component(const Name* n,const AliasTemplateEntity* a,const TemplateParameterEntity* p) {
        return n&&!n->global&&!n->typename_keyword&&!n->dependent_qualifier&&n->components.size==1&&
            sequence_id(n->last(),a,1)&&!graph_.names.find(p->owner,a->name)&&
            selector_written_type_arg(n->last().arguments[0],p->name);
    }
    bool access_iterator_operand(const Expr* e,const TemplateParameterEntity* p,unsigned ord,bool reference) {
        const auto* t=endpoint_operand(e,p->owner,ord);
        if(!t||t->specifiers.size!=1||t->specifiers[0].kind!=DeclSpecKind::Name||
           !endpoint_component(t->specifiers[0].name,access_.types[0],p))return false;
        return reference?cast_reference_declarator(t->declarator,TokenKind::OP_AMP,true,false):
            selector_empty_declarator(t->declarator);
    }
    bool access_alias(const TemplateDecl& td) {
        const auto& d=static_cast<const AliasDecl&>(*td.declaration);
        const auto* a=endpoint_alias(d,access_.owner);
        const auto i=access_.phase-12;
        if(i>=5||!a||!access_constrained(td,a)||!checked_type(a->type))return false;
        const auto* h=a->head;
        const auto* p=h->parameters[0];
        if(i<2) {
            const auto* source=access_.projections[i];
            const auto* n=invocation_name(d.type);
            if(!endpoint_qualified(n,p->owner,access_.detail,h->ordinal,1)||!sequence_id(n->last(),source,1)||
               !selector_written_type_arg(n->last().arguments[0],p->name)||!same_type(a->type,source->type)||
               !same_type(a->type,NativeStrictTemplateAudit::existing_alias(analyzer_,source,p->type)))return false;
        }else if(i==3) {
            if(!endpoint_type_use(endpoint_inner(d.type),access_.types[2],p)||a->stand_in||
               !same_type(a->type,access_strip(d.type,p->owner,access_.placeholders[2],RangeStrip::CvRef)))return false;
        }else {
            const Scope* scope=nullptr;
            const auto* expr=endpoint_decltype(a->type,d.type,scope);
            if(!expr||scope!=p->owner)return false;
            if(i==2) {
                if(!access_iterator_operand(endpoint_indirect(expr),p,h->ordinal,true))return false;
            }else {
                const auto* difference=iterator_binary(expr,TokenKind::OP_MINUS);
                if(!difference||!access_iterator_operand(difference->left,p,h->ordinal,false)||
                   !access_iterator_operand(difference->right,p,h->ordinal,false))return false;
            }
        }
        if(i!=3) {
            if(!NativeStrictTemplateAudit::check_alias_placeholder(analyzer_,a))return false;
            const auto* c=analyzer_.existing_unary_class_specialization(a->stand_in,p->type);
            if(!c||!checked_type(c->type)||c->type->kind!=TypeKind::Class||ClassOf(c->type)!=c||
               !access_.requests.emplace(c,EndpointFamily::Request{a->stand_in,p->type->canonical,nullptr}).second)
                return false;
            access_.placeholders[i]=c->type;
        }
        access_.types[i]=a;
        ++access_.phase;
        ++out_.lookup_identity_checks;
        return true;
    }

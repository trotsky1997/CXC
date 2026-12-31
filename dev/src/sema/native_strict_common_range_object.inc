// SPDX-License-Identifier: Apache-2.0
// Empty function objects with constrained call operators. Unlike a
// dispatch tag, a value here is aggregate-initialized and has no root
// constructor demand. The independently checked one-byte ELF tag must
// nevertheless be present.
    bool access_value(const Binding* b,const Name* n,const VariableEntity* v,const ClassEntity* c,
                      const BracedInitList& list) {
        const unsigned i=access_.phase-29;
        const auto* value=analyzer_.evaluated_value(v);
        if(i>=4||c!=access_.objects[i]||!c||v->constructor||v->templ||v->constant!=ConstantState::Object||
           !list.facts||!value||value->kind!=ValueKind::Class||value->count||value->extra||
           !same_type(value->type,c->type)||!same_type(v->type->unqualified,c->type)||
           !endpoint_qualified(n,b->declared_in,access_.detail,b->ordinal,0)||n->last().identifier!=c->name||
           !dispatch_variables_.insert(v).second)return false;
        access_.values[i]=v;
        ++access_.phase;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool access_variable(const SimpleDecl& d,const Scope* owner) {
        return access_.phase>=29&&access_.phase<=32&&owner==access_.owner&&tag_variable(d,owner,nullptr,true);
    }
    bool access_object(const ClassDecl& d,const Scope* owner) {
        const auto stage=access_.phase;
        if((stage!=23&&stage!=24&&stage!=26&&stage!=28)||owner!=access_.detail||!tag_mode(owner)||
           d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        const unsigned slot=stage<25?stage-23:stage==26?2:3;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||w->attributes||w->storage||w->pack||
           w->members.size!=1+unsigned(slot>=2)||!plain_name(w->name)||w->name->qualified()||
           !w->bases.empty()||w->has_base_clause)return false;
        const auto* entry=graph_.names.find(owner,w->name->last().identifier);
        const auto* b=entry?entry->tag:nullptr;
        if(!b||!isolated_at(owner,b->ordinal)||entry->type!=b||entry->value||b->introduced_by_using||
           b->kind!=BindingKind::Type||b->dependent||b->hidden||b->invisible||b->declared_in!=owner||
           !b->entity||b->entity->kind!=EntityKind::Class||!binding_identity(b))return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        if(c->owner!=owner||c->key!=w->key||c->name!=b->name||c->name!=w->name->last().identifier||
           !c->scope||c->scope->entity!=c||c->scope->kind!=ScopeKind::Class||c->scope->parent!=owner||
           c->scope->directives||c->storage||c->templ||!c->complete||!c->empty||c->anonymous||c->dynamic||
           c->polymorphic||c->dependent_bases||c->members||c->member_count||c->last_member||
           c->user_declared_constructor||c->inherits_constructors||c->default_constructor||
           c->copy_constructor||c->move_constructor||c->copy_assignment||c->move_assignment||
           c->implicit_default_constructor||c->has_conversion_functions||c->bases||c->last_base||c->base_count||
           c->pack||c->packed||c->may_alias||c->alignment_request||c->layout!=FactState::NotStarted||
           !checked_type(c->type)||c->type->kind!=TypeKind::Class||ClassOf(c->type)!=c||c->type->cv||
           c->type->target!=target_model::Target::Linux||c->type->transparent_union())return false;
        const auto* dt=c->destructor;
        if(!dt||dt->owner!=c->scope||!dt->implicit||!dt->trivial||dt->deleted||dt->used||
           dt->definition_demanded||dt->demands||dt->demand_node)return false;
        unsigned i=0;
        for(const auto* method:w->members) {
            if(!method||method->kind!=DeclKind::ConstrainedTemplate||!step(method->location)||
               !access_operator(static_cast<const TemplateDecl&>(*method),c,slot,i++!=0))return false;
        }
        access_.objects[slot]=c;
        ++access_.phase;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool access_requirement(const Expr* e,const TemplateParameterEntity* p,const ConceptEntity* c,unsigned limit) {
        if(!e||e->kind!=ExprKind::Concept||!e->facts||!c||e->facts->entity!=c||
           !same_type(e->facts->type,c->type)||e->facts->category!=ValueCategory::PRValue||
           e->facts->conversion||e->facts->flags!=kValueDependentUse)return false;
        const auto* n=static_cast<const IdExpr*>(e)->name;
        return n&&!n->global&&!n->typename_keyword&&!n->dependent_qualifier&&n->components.size==1&&
            sequence_id(n->last(),c,1)&&selector_written_type_arg(n->last().arguments[0],p->name)&&
            element_lookup(p->owner,c->owner,c->name,n->location,limit);
    }
    bool access_condition(const TemplateDecl& t,const FunctionEntity* f,unsigned slot,bool fallback) {
        const auto* h=HeadOf(f);
        const auto* scope=f->template_parameters;
        const ConstraintPredicate* q=nullptr;
        if(!NativeStrictTemplateAudit::constraint(analyzer_,f,q)||!h||!h->ordinal||!h->parameters||
           h->count!=1||h->trailing_pack!=1||h->argument_defaults||!scope||scope->parent!=f->owner||
           scope->directives||!t.parameters||t.parameters->parameters.size!=1||
           !selector_type_head(t.parameters->parameters[0],h->parameters[0],scope,0,false,
               h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr)||
           !q||q->head!=h||q->parameters!=scope||q->definition!=TemplateConstraint(t)||q->type_constraint_count||
           q->prototype||q->this_type||q->normalized||q->trailing||
           q->normalization_state!=FactState::NotStarted||!concepts_.identities.insert(q).second)return false;
        const auto* p=h->parameters[0];
        if(p->owner!=scope)return false;
        if(slot<2)return access_requirement(q->definition,p,access_.rules[2],h->ordinal);
        const auto* both=iterator_binary(bare(q->definition),TokenKind::OP_LAND);
        return both&&access_requirement(both->left,p,access_.rules[slot==2?8:2],h->ordinal)&&
            access_requirement(fallback?record_negated(both->right):both->right,p,access_.rules[slot+7],h->ordinal);
    }
    bool access_operator(const TemplateDecl& td,const ClassEntity* c,unsigned slot,bool fallback) {
        if(!td.declaration||td.declaration->kind!=DeclKind::Function||!TemplateConstraint(td))return false;
        const auto& d=static_cast<const FunctionDecl&>(*td.declaration);
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* a=d.declarator;
        const bool trailing=slot<2;
        if(d.attributes||!view_method_type(b,f,a,false,c,true,true,1+unsigned(trailing))||
           f->is_static||!f->has_implicit_object()||!f->is_operator||f->operator_token!=TokenKind::OP_LPAREN||
           !f->exception_spec||f->nothrow||f->constructor||f->defaulted||f->deleted||f->internal_linkage||
           f->body!=&d.body||!f->definition_ordinal||f->definition_ordinal!=b->ordinal||f->definition_location!=d.location+1||
           d.body.ctor_initializer||b->access!=Access::Public||!explicit_abi_supported(f)||
           f->type->function_cv!=kConst||f->type->param_count!=1||f->default_arguments||f->parameters->has_defaults||
           f->templ->definition_type||bool(f->templ->trailing_result)!=trailing||f->contracts||graph_.throw_specification(f)||
           !f->scope->children||f->scope->children->next_sibling||f->scope->children->directives||
           !access_condition(td,f,slot,fallback)||!access_.methods.insert(f).second)return false;
        const auto* n=a->name;
        if(n->qualified()||n->components.size!=1||n->last().kind!=NameComponentKind::Operator||
           n->last().op!=f->operator_token||n->last().has_arguments||n->last().template_keyword||n->last().alternative||
           !a->pointers.empty()||a->c_prototype_star||a->c_nested_type_attributes||d.specifiers.size!=2||
           !search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR))return false;
        const auto* h=HeadOf(f);
        const auto* p=h->parameters[0];
        const auto* x=f->parameters->parameters[0];
        const auto* argument=f->type->params[0];
        if(!x||x->default_argument||x->explicit_object||x->specifiers.size!=1||!view_named(x->specifiers[0],p->name)||
           !cast_reference_declarator(x->declarator,TokenKind::OP_LAND,false,false)||
           !checked_type(argument)||argument->kind!=TypeKind::RValueReference||argument->cv||
           !same_type(argument->element,p->type))return false;
        const auto* name=x->declarator->name->last().identifier;
        const auto* actual=f->scope->bindings;
        if(!exchange_parameter(f->scope,actual,name,argument)||!actual->dependent||actual->next||
           graph_.names.find(p->owner,name))return false;
        const auto& qualifiers=a->suffixes[0].qualifiers;
        const auto& spec=qualifiers[1];
        if(spec.kind!=FunctionQualifierKind::Noexcept||!spec.has_operand||!spec.noexcept_operand||
           !NativeStrictTemplateAudit::pending_exception(analyzer_,f,spec.noexcept_operand))return false;
        const auto* result=f->type->element;
        if(slot==2&&fallback) {
            if(!view_named(d.specifiers[1],views_.width_name)||!same_type(result,loan_.size->value_type))return false;
            return access_distance(f,spec.noexcept_operand,name);
        }
        if(!search_word(d.specifiers[1],TokenKind::KW_AUTO))return false;
        if(trailing) {
            const auto* alias=access_.types[slot];
            if(qualifiers[2].kind!=FunctionQualifierKind::TrailingReturn||
               !endpoint_type_use(qualifiers[2].trailing,alias,p)||!same_type(result,access_.placeholders[slot])||
               !element_lookup(p->owner,alias->owner,alias->name,d.location,h->ordinal))return false;
        }else if(result!=analyzer_.auto_placeholder())return false;
        const auto& body=d.body.body->items;
        if(body.size!=1||f->scope->children->bindings||f->scope->children->children)return false;
        const auto* value=inert_return(body[0]);
        const auto* cond=endpoint_noexcept(spec.noexcept_operand);
        if(trailing||fallback) {
            const auto side=unsigned(slot==1);
            return iterator_id(endpoint_argument(value,f->scope->children,h->ordinal,side),name)&&
                iterator_id(endpoint_argument(cond,f->scope,h->ordinal,side),name);
        }
        const auto* member=slot==2?loan_.length:loan_.data;
        return loan_read(value,name,member)&&loan_read(cond,name,member);
    }

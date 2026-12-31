// SPDX-License-Identifier: Apache-2.0
// Match each inline object against its unique checked type. Instantiating
// the empty outer selector must not instantiate its dependent call member.
    bool algorithm_value(const SimpleDecl& d,const Scope* owner) {
        return alg_.next>=Algorithm::Objects&&alg_.next<Algorithm::Objects+9&&owner==access_.owner&&
            tag_variable(d,owner,nullptr,true);
    }
    bool algorithm_product(const ClassEntity* c,const Name* n,const Binding* b,unsigned i) {
        const auto* f=c->templ;
        const auto& arg=n->last().arguments[0];
        if(!f||f->pattern!=alg_.test||f->role!=TemplateRole::Specialization||f->argument_count!=1||!f->arguments||
           f->dependent||f->primary_arguments||f->dependent_repeats||f->definition_state!=FactState::Done||
           f->definition||f->definition_parameters||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->partial||f->alias_stand_in||c->members||!c->empty||!c->complete||
           !c->scope||c->scope->entity!=c||c->scope->directives||c->layout!=FactState::NotStarted||
           !c->destructor||!c->destructor->trivial||!c->destructor->implicit||c->destructor->used||
           c->destructor->definition_demanded||c->default_constructor||c->copy_constructor||c->move_constructor||
           c->user_declared_constructor||arg.type||arg.pack||!arg.expression||
           !algorithm_enumerator(arg.expression,b->declared_in,i-3,b->ordinal,true))return false;
        const auto* x=f->arguments[0];
        if(!checked_type(x)||x->kind!=TypeKind::Value||x->entity||x->bound!=i-3||
           !same_type(x->element,alg_.modes->type))return false;
        const auto* primary=alg_.quantifier;
        const auto* entry=graph_.names.find(c->scope,primary->name);
        const auto* fn=entry&&entry->functions&&!entry->functions->next?function(entry->functions->binding):nullptr;
        const ConstraintPredicate* predicate=nullptr;
        const auto* h=fn?HeadOf(fn):nullptr;
        if(!fn||fn->owner!=c->scope||!fn->templated||fn->used||fn->definition_demanded||fn->instantiated||
           fn->name!=primary->name||PatternOf(fn)!=primary||ArgumentsOf(fn)||!fn->body||
           fn->definition_location!=primary->definition_location||!fn->definition_ordinal||
           fn->definition_ordinal!=alg_.test->templ->definition_ordinal||
           entry->functions->binding->ordinal>=b->ordinal||entry->functions->binding->declared_in!=c->scope||
           entry->functions->binding->introduced_by_using||entry->functions->binding->invisible||
           entry->functions->binding->hidden||!same_type(entry->functions->binding->type,fn->type)||!h||h->count!=3||!h->parameters||
           !fn->template_parameters||fn->template_parameters->parent!=c->scope||fn->template_parameters->directives||
           !NativeStrictTemplateAudit::constraint(analyzer_,fn,predicate)||!predicate||predicate->head!=h||
           predicate->parameters!=fn->template_parameters||predicate->normalized||
           predicate->normalization_state!=FactState::NotStarted||predicate->definition||predicate->trailing||
           predicate->this_type||predicate->prototype||predicate->type_constraint_count!=1||
           !predicate->type_constraints||predicate->type_constraints[0].index||
           !expected_param_name(predicate->type_constraints[0].name,alg_.readable->name)||
           !concepts_.identities.insert(predicate).second||
           fn->demand_node||fn->demands||fn->odr_use_observations||!fn->is_operator||
           fn->operator_token!=TokenKind::OP_LPAREN||!fn->member||!fn->is_constexpr||
           !access_.methods.insert(fn).second)return false;
        alg_.objects[i]=c;
        return true;
    }
    bool algorithm_object_value(const Binding* b,const Name* n,const VariableEntity* v,const ClassEntity* c,
                                const BracedInitList& list) {
        const unsigned i=alg_.next-Algorithm::Objects;
        const bool product=i>=3&&i<=5;
        const auto* value=analyzer_.evaluated_value(v);
        if(i>=9||!c||v->constructor||v->templ||v->constant!=ConstantState::Object||
           !list.facts||!value||value->kind!=ValueKind::Class||value->count||value->extra||
           !same_type(value->type,c->type)||!same_type(v->type->unqualified,c->type)||
           !endpoint_qualified(n,b->declared_in,access_.detail,b->ordinal,unsigned(product))||
           n->last().identifier!=c->name||!dispatch_variables_.insert(v).second)return false;
        if(product?!algorithm_product(c,n,b,i):c!=alg_.objects[i])return false;
        alg_.values[i]=v;
        ++alg_.next;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool algorithm_tags() {
        if(!alg_.next)return true;
        for(const auto* v:alg_.values) {
            if(!v)return false;
            out_.inline_tags.push_back(v);
            ++out_.constant_value_checks;
        }
        return true;
    }
    bool algorithm_specialization(const SpecializationKey& key,const Entity* e) {
        if(!alg_.test||key.primary!=alg_.test)return true;
        for(unsigned i=3;i<=5;++i)
            if(e==alg_.objects[i]) {
                if((alg_.actual&(1u<<i))||key.count!=1||key.arguments!=alg_.objects[i]->templ->arguments)return false;
                alg_.actual|=1u<<i;
                return true;
            }
        return false;
    }

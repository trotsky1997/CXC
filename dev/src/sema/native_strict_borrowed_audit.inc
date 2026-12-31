// SPDX-License-Identifier: Apache-2.0
// Reconcile all specializations, including short keys and nondependent
// but incomplete result types. A cache hit outside a counted declaration
// is a use even when no definition or selected call appears.
    bool loan_demand(const Entity* entity) const {
        if(!loan_.primary||!entity||entity->kind!=EntityKind::Function)return false;
        const auto* f=static_cast<const FunctionEntity*>(entity);
        return loan_.methods.contains(f)||loan_.methods.contains(f->primary)||loan_.methods.contains(PatternOf(f));
    }
    bool loan_condition(const SpecializationKey& key,const Entity* entity) {
        if(!loan_.complete||!dormant_variable(key,entity,2)||!checked_type(key.arguments[0])||
           !same_type(key.arguments[1],loan_.item->type))return false;
        const auto* e=key.arguments[0];
        if((e->cv&&e->cv!=kConst)||!same_type(e->unqualified,loan_.source))return false;
        auto& count=loan_.checks[e->cv==kConst];
        const auto* v=static_cast<const VariableEntity*>(entity);
        if(!count||v->templ->specialization_repeats==UINT8_MAX||v->templ->specialization_repeats!=count-1)
            return false;
        count=0;
        return true;
    }
    bool loan_formation(const SpecializationKey& key,const Entity* entity,bool& forward) {
        if(!loan_.primary)return true;
        if(loan_demand(entity)||loan_demand(key.primary))return false;
        const auto* c=entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(entity):nullptr;
        auto it=loan_.requests.find(c);
        if(it==loan_.requests.end())return key.primary!=loan_.primary&&!borrowed_family(c);
        const auto* f=c->templ;
        auto& request=it->second;
        if(!f||!loan_.complete||f->pattern!=key.primary||f->argument_count!=2||!f->arguments||
           (key.count!=1&&key.count!=2)||!(request.keys&key.count)||!key.arguments||
           key.arguments[0]!=f->arguments[0]||(key.count==2&&key.arguments!=f->arguments)||
           !request.remaining||f->dependent_repeats==UINT8_MAX||f->dependent_repeats!=request.remaining-1||
           c->complete||c->scope||c->members||f->definition||f->definition_parameters||f->explicit_instantiation||
           f->extern_instantiation||f->explicit_specialization||f->definition_state!=FactState::NotStarted||
           c->layout!=FactState::NotStarted)return false;
        forward=key.primary!=loan_.primary;
        if(forward&&(key.count!=2||!forwards_.contains(c)||
           (key.primary!=loan_.resizable&&key.primary!=loan_.text)))return false;
        request.keys&=~key.count;
        if(!request.keys)loan_.requests.erase(it);
        return true;
    }
    bool loan_finish() {
        if(!loan_.primary)return true;
        if(!loan_.complete||loan_.guides!=6||loan_.projections!=2||
           !loan_.requests.empty()||loan_.checks[0]||loan_.checks[1]||loan_.methods.size()!=38)return false;
        for(const auto* f:loan_.methods)
            if(!step(UINT32_MAX)||definitions_.contains(f)||template_patterns_.contains(f)||
               f->used||f->definition_demanded||f->demand_node||f->last_demand||f->demands||
               f->odr_use_observations||f->demand_mark||f->instantiated)return false;
        return true;
    }

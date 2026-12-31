// SPDX-License-Identifier: Apache-2.0
// A deferred expression can already have requested types and variables.
// Reconcile every occurrence with an actual dormant specialization in
// the common cache walk. Unobserved keys and counter saturation fail.
    struct ExtentResult {
        const Type *element,*width;
        unsigned location,count;
    };
    std::unordered_map<const ClassEntity*,ExtentResult> extent_returns_;
    struct ExtentCheck {
        const Type *element,*parameter;
        // Simple variable, construction from T&, construction from T&&.
        unsigned counts[3]={};
    };
    std::unordered_map<const Entity*,ExtentCheck> extent_checks_;
    const Type* extent_alias(const Binding* cv,const TemplateHead* h) {
        const auto* provider=static_cast<const AliasTemplateEntity*>(cv->entity);
        const auto* t=NativeStrictTemplateAudit::existing_alias(analyzer_,provider,h->parameters[0]->type);
        return checked_type(t)&&t->kind==TypeKind::TemplateParameter&&!t->cv?t->canonical:nullptr;
    }
    bool extent_result_use(const ClassEntity* record,unsigned location,const Binding* cv,const TemplateHead* h) {
        const auto* elem=extent_alias(cv,h);
        const auto* width=h->parameters[1]->type->canonical;
        if(!elem||!value_parameter_identity(width,h->parameters[1]))return false;
        auto& x=extent_returns_.try_emplace(record,ExtentResult{elem,width,location,0}).first->second;
        if(x.element!=elem||x.width!=width||x.count>=UINT8_MAX)return false;
        ++x.count;
        return true;
    }
    bool extent_result(const SpecializationKey& key,const ClassEntity* c,const ClassEntity* primary) {
        const auto& x=extent_returns_.at(primary);
        const auto* f=c->templ;
        if(!record_form_identity(primary,c,false)||key.count!=2||f->arguments!=key.arguments||
           key.arguments[0]!=x.element||key.arguments[1]!=x.width||
           f->specialization_location!=x.location||f->dependent_repeats!=x.count-1||
           !extent_use(c,x.location,x.count))return false;
        extent_returns_.erase(primary);
        return true;
    }
    bool extent_check_use(const VariableEntity* v,const TemplateHead* h,const Binding* cv,unsigned index) {
        const auto* param=h->parameters[0]->type->canonical;
        const auto* elem=cv?extent_alias(cv,h):param;
        if(!param||!elem||index>=3)return false;
        auto& x=extent_checks_.try_emplace(v,ExtentCheck{elem,param}).first->second;
        if(x.element!=elem||x.parameter!=param)return false;
        if(x.counts[index]>=3) {
            unknown(UINT32_MAX,"saturated variable-template requests for fixed extent");return false;
        }
        ++x.counts[index];
        return true;
    }
    bool extent_variable(const SpecializationKey& key,const Entity* entity) {
        auto& x=extent_checks_.at(key.primary);
        if(!dormant_variable(key,entity,x.element==x.parameter?1:2)||key.arguments[0]!=x.element)return false;
        unsigned index=0;
        if(key.count==2) {
            const auto* pack=key.arguments[1];
            if(!checked_type(pack)||pack->kind!=TypeKind::Pack||pack->param_count!=1||!pack->params)return false;
            const auto* ref=pack->params[0];
            if(!checked_type(ref)||!reference(ref)||ref->cv||ref->element!=x.parameter)return false;
            index=ref->kind==TypeKind::LValueReference?1u:2u;
        }
        const auto* t=static_cast<const VariableEntity*>(entity)->templ;
        if(!x.counts[index]||t->specialization_repeats!=x.counts[index]-1)return false;
        x.counts[index]=0;
        if(!x.counts[0]&&!x.counts[1]&&!x.counts[2])extent_checks_.erase(key.primary);
        return true;
    }

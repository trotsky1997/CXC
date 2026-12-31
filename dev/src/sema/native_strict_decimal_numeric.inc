// SPDX-License-Identifier: Apache-2.0
// Two dependent uses of the arithmetic traits family. The class and
// constructor template parameters have different depths. Neither key
// grants access to an object or selects a concrete floating operation.
    enum class FpNumeric { Iec,Radix,Digits,MaxExponent,MaxDigits10 };
    struct FpProjection {
        const ClassEntity* family=nullptr;
        const TemplateParameterEntity* argument=nullptr;
        uint32_t locations[4]{};
        unsigned count=0,mask=0;
        bool seen=false;
    };
    FpProjection fp_traits_[2];

    bool fp_numeric_value(const ClassEntity* c,const Identifier* id,FpNumeric field,bool narrow) {
        using F=FundamentalType;
        unsigned slot=field==FpNumeric::Iec?6:field==FpNumeric::Radix?10:field==FpNumeric::Digits?11:
                      field==FpNumeric::MaxExponent?15:13;
        const unsigned bits=field==FpNumeric::Iec?1:field==FpNumeric::Radix?2:
                            field==FpNumeric::Digits?(narrow?24:53):field==FpNumeric::MaxExponent?
                            (narrow?128:1024):(narrow?9:17);
        const auto* b=c->scope->bindings;
        while(slot--) {
            if(!b||!step(UINT32_MAX)||b->kind!=BindingKind::Variable)return false;
            b=b->next;
        }
        if(!b||b->kind!=BindingKind::Variable||b->name!=id||b->access!=Access::Public||
           !b->entity||b->entity->kind!=EntityKind::Variable)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        return numeric_constants_.contains(v)&&v->owner==c->scope&&v->name==id&&v->type->kind==TypeKind::Fundamental&&
            v->type->fundamental==(field==FpNumeric::Iec?F::Bool:F::Int)&&v->value.bits==bits;
    }
    bool fp_numeric(const Scope* from,const TemplateParameterEntity* arg,const Expr* e,FpNumeric field) {
        const auto* n=expected_id(e);
        if(!from||!arg||!arg->name||!arg->type||!arg->owner||!n||n->components.size!=3||e->facts||
           e->explicit_c_extension||e->adl_only||!step(e->location)||!invoke_component(n->last(),0)||
           !invoke_component(n->components[1],1)||!selector_written_type_arg(n->components[1].arguments[0],arg->name)||
           !element_lookup(from,arg->owner,arg->name,n->location))return false;
        const auto& part=n->components[1];
        const ClassEntity* family=nullptr;
        for(const auto& row:numeric_primaries_) {
            if(!row.first||!step(n->location))return false;
            if(row.first->name!=part.identifier)continue;
            if(family||!element_namespace(from,n,row.first->owner,1,2))return false;
            family=row.first;
        }
        if(!family)return false;
        const auto* item=graph_.names.find(family->owner,part.identifier);
        if(!item||!item->type||item->type!=item->tag||item->type->entity!=family||item->value||
           !IsClassTemplate(item->type)||item->type->introduced_by_using)return false;
        unsigned matches=0;
        for(const auto* c:numeric_specializations_) {
            if(!step(n->location)||!c||!c->templ)return false;
            if(c->templ->pattern!=family)continue;
            const auto type=c->templ->arguments[0]->fundamental;
            const bool narrow=type==FundamentalType::Float;
            if(!narrow&&type!=FundamentalType::Double)continue;
            const unsigned bit=narrow?1:2;
            if((matches&bit)||!fp_numeric_value(c,n->last().identifier,field,narrow))return false;
            matches|=bit;
        }
        auto& entry=fp_traits_[field==FpNumeric::MaxDigits10?1:0];
        const unsigned role=1u<<unsigned(field);
        if(matches!=3||(entry.mask&role)||entry.count==4||
           (entry.count&&(entry.family!=family||entry.argument!=arg)))return false;
        entry.family=family;
        entry.argument=arg;
        entry.locations[entry.count++]=part.location;
        entry.mask|=role;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool fp_numeric_form(const SpecializationKey& key,const ClassEntity* c) {
        const auto* t=c->templ;
        if(!t->dependent||t->role!=TemplateRole::Specialization||t->arguments!=key.arguments||
           t->definition||t->definition_parameters||t->partial||t->partials||t->alias_stand_in||
           t->definition_state!=FactState::NotStarted||t->explicit_specialization||t->explicit_instantiation||
           t->extern_instantiation||c->complete||c->scope||c->members||c->layout!=FactState::NotStarted||
           c->name!=key.primary->name||c->owner!=key.primary->owner)return false;
        for(auto& entry:fp_traits_) {
            if(!entry.count||entry.seen||entry.family!=key.primary||entry.count!=unsigned(t->dependent_repeats)+1||
               !same_type(entry.argument->type,key.arguments[0]))continue;
            for(unsigned i=0;i<entry.count;++i)if(entry.locations[i]==t->specialization_location) {
                entry.seen=true;
                return true;
            }
        }
        return false;
    }
    bool fp_numeric_complete() const {
        const auto& a=fp_traits_[0];
        const auto& b=fp_traits_[1];
        return (!a.count||(a.mask==15&&a.seen))&&
            (!b.count||(b.mask==16&&b.seen&&a.seen&&a.family==b.family&&a.argument!=b.argument));
    }

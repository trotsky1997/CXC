// SPDX-License-Identifier: Apache-2.0
// Only concrete semantic cache entries tied to the checked type
// expressions are reserved. No type, call or constraint is instantiated.
    enum class RangeTest { Pointer,Same,Object,Lvalue,Integral,Const,Borrow };
    enum class RangeStrip { Pointer,Cv,CvRef,Reference };
    bool access_key(const SpecializationKey& key,const Entity* entity) {
        const auto it=access_.requests.find(entity);
        if(it==access_.requests.end())return false;
        const auto& x=it->second;
        if(x.primary!=key.primary||!key.arguments||key.count!=1+unsigned(x.second!=nullptr)||
           key.arguments[0]!=x.first||(x.second&&key.arguments[1]!=x.second))return false;
        if(entity->kind==EntityKind::Class) {
            const auto* c=static_cast<const ClassEntity*>(entity);
            const auto* f=c->templ;
            if(!f||f->arguments!=key.arguments||f->argument_count!=key.count||f->pattern!=key.primary||
               f->role!=TemplateRole::Specialization||f->dependent_repeats||!f->dependent||f->explicit_specialization||
               f->explicit_instantiation||f->extern_instantiation||f->definition_state!=FactState::NotStarted||
               f->definition||f->definition_parameters||f->partial||f->partials||
               c->complete||c->members||c->scope||c->layout!=FactState::NotStarted)return false;
        }else {
            if(entity->kind!=EntityKind::Variable)return false;
            const auto* v=static_cast<const VariableEntity*>(entity);
            if(!v->templ||v->templ->specialization_repeats!=x.repeats||v->templ->demanded||v->templ->explicit_definition||
               (v!=access_.text&&!dormant_variable(key,v,key.count)))return false;
        }
        access_.requests.erase(it);
        return true;
    }
    const Type* access_strip(const TypeId* syntax,const Scope* scope,const Type* inner,RangeStrip role) {
        const auto* n=transform_name(syntax);
        const auto* b=comparison_binding(n,scope,false,1);
        if(!inner||!b||!b->introduced_by_using||!(b=shape_import(b))||b->entity->kind!=EntityKind::AliasTemplate)
            return nullptr;
        const auto* a=static_cast<const AliasTemplateEntity*>(b->entity);
        const auto* cls=transform_named_alias(n,b->declared_in);
        const auto* member=transform_member(cls);
        if(role==RangeStrip::Pointer) {
            if(!a->type||a->type->kind!=TypeKind::TemplateParameter||!a->type->entity||
               a->type->entity->kind!=EntityKind::TemplateParameter||!a->head||a->head->count!=1||
               !a->head->parameters||!a->head->parameters[0])return nullptr;
            const auto* q=static_cast<const TemplateParameterEntity*>(a->type->entity)->qualifier;
            const auto* form=q&&q->kind==TypeKind::Class?ClassOf(q):nullptr;
            cls=form&&form->templ?form->templ->pattern:nullptr;
            const auto it=remove_pointer_patterns_.find(cls);
            if(it==remove_pointer_patterns_.end())return nullptr;
            member=it->second.member;
            if(!same_type(dependent_member_argument(a->type,cls,member),a->head->parameters[0]->type))return nullptr;
        }else if(role==RangeStrip::Reference) {
            if(!cls||!transform_mask(cls,transform_lref|transform_rref))return nullptr;
        }else {
            const auto it=cv_compositions_.find(cls);
            if(it==cv_compositions_.end()||it->second.ref_first!=(role==RangeStrip::CvRef))return nullptr;
        }
        const auto* t=NativeStrictTemplateAudit::existing_alias(analyzer_,a,inner);
        if(!same_type(dependent_member_argument(t,cls,member),inner))return nullptr;
        const auto* c=analyzer_.existing_unary_class_specialization(cls,inner);
        // Removing cv/ref from a bare first template parameter uses an
        // existing canonical transform, already verified by type_shape.
        if(role==RangeStrip::CvRef&&same_type(inner,comparison_.first))return t->canonical;
        if(!c||!access_.requests.emplace(c,EndpointFamily::Request{cls,inner->canonical,nullptr}).second)
            return nullptr;
        return t->canonical;
    }
    const VariableEntity* access_trait(const Name* n,const Scope* scope,RangeTest test) {
        if(test==RangeTest::Same)return comparison_trait(n,scope,GnuTrait::IsIntegral,true);
        if(test==RangeTest::Object||test==RangeTest::Integral)
            return comparison_trait(n,scope,test==RangeTest::Object?GnuTrait::IsObject:GnuTrait::IsIntegral,false);
        const auto* b=comparison_binding(n,scope,true,1);
        if(!b||b->introduced_by_using||b->kind!=BindingKind::Variable||b->entity->kind!=EntityKind::Variable)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!inert_shape_values_.contains(v)||!v->templ||!v->templ->initializer)return nullptr;
        const auto* id=expected_id(v->templ->initializer->expression);
        if(!id||id->components.size!=2)return nullptr;
        const auto* slot=graph_.names.find(v->owner,id->components[0].identifier);
        const auto* type=slot?slot->type:nullptr;
        if(!type||!IsClassTemplate(type)||!type->entity||type->entity->kind!=EntityKind::Class)return nullptr;
        const auto* c=static_cast<const ClassEntity*>(type->entity);
        if(test==RangeTest::Pointer)return pointer_delegates_.contains(c)?v:nullptr;
        const auto it=unary_predicates_.find(c);
        const auto role=test==RangeTest::Const?UnaryPredicateKind::Const:UnaryPredicateKind::Lvalue;
        return it!=unary_predicates_.end()&&it->second.partial&&it->second.kind==role?v:nullptr;
    }
    bool access_check(const Expr* expression,const Scope* scope,RangeTest test,const Type* a,const Type* b=nullptr,bool repeated=false) {
        const auto* n=expression&&!expression->facts&&!expression->adl_only?expected_id(expression):nullptr;
        if(!n||!a||!a->canonical||comparison_.owner!=loan_.primary->owner||
           comparison_.next!=Comparison::Done||bool(b)!=(test==RangeTest::Same))return false;
        const auto* v=test==RangeTest::Borrow?access_.permit:access_trait(n,scope,test);
        if(!v||n->components.empty()||n->last().identifier!=v->name)return false;
        if(test==RangeTest::Borrow&&(n->global||n->typename_keyword||n->dependent_qualifier||
           n->components.size!=1||!sequence_id(n->last(),v,1)||!element_lookup(scope,v->owner,v->name,n->location)))return false;
        const auto* first=a->canonical;
        const auto* second=b?b->canonical:nullptr;
        const auto* form=NativeStrictTemplateAudit::formed_flag(analyzer_,v,first,second);
        if(!form)return false;
        auto [it,initial]=access_.requests.emplace(form,EndpointFamily::Request{v,first,second});
        if(!repeated)return initial;
        auto& r=it->second;
        if(initial||r.primary!=v||r.first!=first||r.second!=second||r.repeats)return false;
        ++r.repeats;
        return true;
    }
    static const TypeId* endpoint_type(const Expr* e,unsigned index=0) {
        const auto* n=expected_id(e);
        if(!n||n->components.empty()||n->last().arguments.size<=index)return nullptr;
        const auto& a=n->last().arguments[index];
        return !a.pack&&!a.expression?a.type:nullptr;
    }
    static const TypeId* endpoint_inner(const TypeId* t) {
        const auto* n=invocation_name(t);
        if(!n||n->components.size!=1||!invoke_component(n->last(),1))return nullptr;
        const auto& a=n->last().arguments[0];
        return !a.expression&&!a.pack?a.type:nullptr;
    }

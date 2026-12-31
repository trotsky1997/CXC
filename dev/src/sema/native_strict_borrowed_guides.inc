// SPDX-License-Identifier: Apache-2.0
// The declared guides pair one input with its matching result. No
// implicit candidates, partial substitutions or completed results.
    bool loan_buffer_guide(const FunctionEntity* f,const Declarator* d,const Type* type) {
        const auto* arg=f->parameters->parameters[0];
        const auto* p=HeadOf(f)->parameters;
        if(!d||d->name||d->attributes||d->abstract||d->pack!=PackPosition::None||!d->pointers.empty()||
           d->c_prototype_star||d->c_nested_type_attributes||d->suffixes.size!=1||!loan_unnamed(d->nested)||
           !loan_pointer(d->nested,TokenKind::OP_AMP)||!view_named(arg->specifiers[0],p[0]->name)||
           type->kind!=TypeKind::LValueReference)return false;
        const auto& suffix=d->suffixes[0];
        const auto* a=type->element;
        if(suffix.kind!=DeclaratorSuffixKind::Array||suffix.array_star||suffix.array_static||suffix.array_cv||
           !unqualified_id(suffix.bound,p[1]->name)||!checked_type(a)||a->kind!=TypeKind::Array||a->cv||
           a->runtime_array()||a->has_array_bound()||a->c_variably_modified||!same_type(a->element,p[0]->type)||
           !checked_type(a->owner)||a->owner->kind!=TypeKind::TemplateParameter||!a->owner->entity||
           a->owner->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* slot=static_cast<const TemplateParameterEntity*>(a->owner->entity);
        return slot->named==p[1]->canonical&&!slot->pending&&slot->expression&&
            (!extent_bounds_.insert(slot).second||
             (slot->expression==suffix.bound&&slot->expression_scope==p[0]->owner));
    }
    bool loan_char_result(const Name* n,const ClassEntity* form) {
        if(!n||n->components.size!=1||n->global||n->typename_keyword||n->dependent_qualifier||
           !sequence_id(n->last(),loan_.primary,1)||!record_form_identity(loan_.primary,form,false,true)||
           !loan_fundamental(n->last().arguments[0],TokenKind::KW_CHAR,true))return false;
        const auto* ch=form->templ->arguments[0];
        const auto* width=form->templ->arguments[1];
        return checked_type(ch)&&ch->cv==kConst&&ch->kind==TypeKind::Fundamental&&ch->fundamental==FundamentalType::Char&&
            checked_type(width)&&width->kind==TypeKind::Value&&width->bound==UINT64_MAX&&
            same_type(width->element,loan_.size->value_type)&&loan_request(form,n->last().location,true);
    }
    bool loan_guide(const TemplateDecl& td,const Scope* owner) {
        const auto& d=static_cast<const DeductionGuideDecl&>(*td.declaration);
        const auto* primary=loan_.primary;
        const unsigned i=loan_.guides;
        if(d.name!=primary->name||td.kind!=DeclKind::Template||d.is_explicit||d.explicit_condition||
           !d.parameters||d.parameters->has_defaults||d.parameters->ellipsis||d.parameters->parameters.size!=1||
           TemplateConstraint(td)||i>=6||!step(td.location))return false;
        const auto* f=NativeStrictTemplateAudit::declared_guide(analyzer_,primary,6,i);
        const auto* h=f?HeadOf(f):nullptr;
        const ConstraintPredicate* constraint=nullptr;
        if(!h||!h->parameters||f->templ->deduction_guide!=DeductionGuideKind::Declared||!f->templ->trailing_result||
           !f->templated||f->member||f->defined||f->body||f->scope||f->owner!=owner||f->name!=d.name||
           f->is_explicit||f->default_arguments||f->parameters!=d.parameters||f->primary||PatternOf(f)||ArgumentsOf(f)||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->instantiated||
           f->instantiation!=FactState::NotStarted||f->used||f->definition_demanded||f->demand_node||f->demands||
           f->last_demand||f->demand_mark||!NativeStrictTemplateAudit::constraint(analyzer_,f,constraint)||constraint)
            return false;
        const auto* type=f->type;
        const auto source=!i?LoanSource::Buffer:i<3?LoanSource::Aggregate:i<5?LoanSource::Resizable:LoanSource::Text;
        if(!checked_type(type)||type->kind!=TypeKind::Function||type->param_count!=1||!type->params||
           type->variadic||type->cv||type->function_cv||!checked_type(type->element)||type->element->cv||
           type->element->kind!=TypeKind::Class||!loan_head(td,f,source,false))return false;
        if(!loan_source(f,source,i==2||i==4,false,true))return false;
        const auto* result=transform_name(d.result);
        const auto* form=ClassOf(type->element);
        if(i<3) {
            if(!loan_fixed_form(form,primary,result,h,true,i==2))return false;
        }else if(i<5) {
            if(!loan_dynamic(result,type->element,h->parameters[0],i==4))return false;
        }else if(!loan_char_result(result,form))return false;
        ++loan_.guides;
        return loan_.methods.insert(f).second;
    }

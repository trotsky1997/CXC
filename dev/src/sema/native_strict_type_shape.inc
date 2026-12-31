// SPDX-License-Identifier: Apache-2.0
// Structural claims for dependent type predicates are declaration only.
// Keep the checked concrete trivial-copy and value-read rules separate.
    std::unordered_map<const ClassEntity*,const ClassEntity*> inert_shape_predicates_;
    std::unordered_set<const VariableEntity*> inert_shape_values_;
#include "sema/native_strict_fixed_storage.inc"
    bool inert_shape_predicate(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||t.kind!=DeclKind::Template||!t.declaration||!t.parameters||
           t.parameters->parameters.empty()||t.parameters->parameters.size>3)return false;
        if(t.declaration->kind==DeclKind::Class&&!extent_readers_.empty()&&extent_projection(t,owner))return true;
        if(t.declaration->kind==DeclKind::Class&&fixed_storage_declaration(t,owner))return true;
        if(t.declaration->kind==DeclKind::Alias&&fixed_storage_projection(t,owner))return true;
        if(t.declaration->kind==DeclKind::Class&&common_pair_declaration(t,owner))return true;
        if(t.parameters->parameters.size>2)return false;
        if(t.declaration->kind==DeclKind::Class)return type_only_template(t,owner)||
            enum_selector_candidate(t,owner)||type_only_trivial_copy(t,owner);
        return t.declaration->kind==DeclKind::Simple&&
            type_only_trivial_copy_forward(t,owner);
    }
    bool shape_pattern_head(const TemplateDecl& t,const TemplateHead* h,const Scope* scope,
                            const Scope* shape_owner,const Scope* owner) {
        const auto count=t.parameters->parameters.size;
        const bool pack=shape_owner&&(count==2||count==3)&&t.parameters->parameters[count-1]&&
            t.parameters->parameters[count-1]->pack;
        if(!h->parameters||h->count!=count||h->trailing_pack!=(pack?count-1:h->count)||
           (shape_owner&&(owner!=shape_owner||!scope||scope->parent!=owner||
                          !NativeStrictTemplateAudit::unconstrained(analyzer_,h))))return false;
        for(uint32_t i=0;i<h->trailing_pack;++i)
            if(!selector_type_head(t.parameters->parameters[i],h->parameters[i],scope,i,false,
                   h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr)||
               (shape_owner&&h->parameters[i]->owner!=scope))return false;
        if(!pack)return true;
        return shape_named_pack(t,h,scope,count-1);
    }
    bool shape_named_pack(const TemplateDecl& t,const TemplateHead* h,const Scope* scope,uint32_t i) {
        const auto* wp=t.parameters->parameters[i];
        const auto* p=h->parameters[i];
        if(wp->kind!=TemplateParameterKind::Type||!wp->name||wp->default_type||wp->default_value||
           (h->defaults&&h->defaults[i])||(h->default_values&&h->default_values[i])||
           !p||p->name!=wp->name||p->non_type||!p->pack||p->template_template||p->index!=i||p->value_type||
           !p->type||p->type->kind!=TypeKind::TemplateParameter||p->type->cv||p->owner!=scope)return false;
        const auto* c=p->canonical;
        const auto* entry=graph_.names.find(scope,p->name);
        const auto* b=entry?entry->type:nullptr;
        return c&&c->canonical==c&&!c->name&&!c->non_type&&c->pack&&!c->template_template&&
            c->depth==p->depth&&c->index==p->index&&same_type(p->type,c->type)&&b&&
            b->entity==p&&b->declared_in==scope&&same_type(b->type,p->type);
    }
    static bool shape_pack_operand(const TypeId* x,const Identifier* name) {
        if(!x||x->specifiers.size!=1||x->specifiers[0].kind!=DeclSpecKind::Name||
           !expected_param_name(x->specifiers[0].name,name))return false;
        const auto* d=x->declarator;
        return d&&d->abstract&&!d->name&&!d->nested&&d->pointers.empty()&&d->suffixes.empty()&&!d->attributes&&
            d->pack==PackPosition::BeforeName&&!d->c_prototype_star&&!d->c_nested_type_attributes;
    }
    bool shape_reference_operand(const TypeId* x,const Identifier* name,GnuTrait kind) {
        if(!x||x->specifiers.size!=1||x->specifiers[0].kind!=DeclSpecKind::Decltype||
           !selector_empty_declarator(x->declarator))return false;
        const auto* e=x->specifiers[0].operand;
        const auto* tr=e&&e->kind==ExprKind::BuiltinTrait?static_cast<const BuiltinTraitExpr*>(e):nullptr;
        return tr&&tr->trait==kind&&!tr->operand&&tr->types.size==1&&
            expected_param_name(transform_name(tr->types[0]),name);
    }
    bool shape_operand_identity(const TemplateDecl& t,const BuiltinTraitExpr& trait) {
        const auto& args=t.parameters->parameters;
        if(!args[0]||!args[0]->name)return false;
        const auto* name=args[0]->name;
        if(trait.trait==GnuTrait::IsConstructible||trait.trait==GnuTrait::IsNothrowConstructible) {
            if(trait.types.size!=2||!expected_param_name(transform_name(trait.types[0]),name))return false;
            if(args.size==2)return args[1]&&args[1]->pack&&shape_pack_operand(trait.types[1],args[1]->name);
            return shape_reference_operand(trait.types[1],name,GnuTrait::AddRvalueReference);
        }
        if(trait.trait==GnuTrait::IsNothrowAssignable)return args.size==1&&trait.types.size==2&&
            shape_reference_operand(trait.types[0],name,GnuTrait::AddLvalueReference)&&
            shape_reference_operand(trait.types[1],name,GnuTrait::AddRvalueReference);
        // Only direct declaration operands. Even a complete-class query
        // has no value here; the cache audit rejects a concrete selection.
        const bool unary=(trait.trait>=GnuTrait::IsClass&&trait.trait<=GnuTrait::IsScopedEnum)||
            trait.trait==GnuTrait::IsAggregate||trait.trait==GnuTrait::IsTrivial||
            trait.trait==GnuTrait::IsTriviallyDestructible||trait.trait==GnuTrait::IsNothrowDestructible;
        if(!unary&&trait.trait!=GnuTrait::IsBaseOf&&trait.trait!=GnuTrait::IsConvertible&&
           trait.trait!=GnuTrait::IsAssignable)return false;
        if(trait.types.size!=(unary?1u:2u)||t.parameters->parameters.size!=trait.types.size)return false;
        for(uint32_t i=0;i<trait.types.size;++i) {
            const auto* wp=t.parameters->parameters[i];
            if(!wp||!wp->name||!expected_param_name(transform_name(trait.types[i]),wp->name))return false;
        }
        return true;
    }
    const Binding* shape_import(const Binding* b) {
        // Only an actual using-declaration of the checked template, with
        // the original entity and full canonical alias type, is equivalent.
        const auto* owner=b->entity->owner;
        if(!owner||owner->kind!=ScopeKind::Namespace||!b->name||b->kind!=BindingKind::TypeAlias||
           b->hidden||b->invisible||b->aligned_alias)return nullptr;
        const auto* entry=graph_.names.find(owner,b->name);
        const auto* original=entry?entry->type:nullptr;
        if(!original||original->introduced_by_using||original->declared_in!=owner||original->entity!=b->entity||
           original->name!=b->name||!same_type(original->type,b->type))return nullptr;
        return original;
    }
    bool shape_value_demand(const Entity* entity) const {
        if(!entity||entity->kind!=EntityKind::Variable)return false;
        const auto* v=static_cast<const VariableEntity*>(entity);
        return inert_shape_values_.contains(v)||(v->templ&&inert_shape_values_.contains(v->templ->pattern));
    }
    std::unordered_set<const ClassEntity*> forwarded_shapes_;
    bool shape_instance(const SpecializationKey& key,const Entity* entity) {
        if(key.primary==loan_.compatibility)return loan_condition(key,entity);
        if(!extent_checks_.empty()&&extent_checks_.contains(key.primary))
            return extent_variable(key,entity);
        if(binary_.same&&key.primary==binary_.same&&binary_variable(key,entity))return true;
        if(shape_value_demand(key.primary))return key.primary==concepts_.accepts?
            callable_formation(key,entity):comparison_variable(key,entity);
        if(shape_value_demand(entity)||
           invocation_demand(key.primary)||invocation_demand(entity))return false;
        const auto* c=entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(entity):nullptr;
        const auto* f=c?c->templ:nullptr;
        const auto* primary=key.primary->kind==EntityKind::Class?static_cast<const ClassEntity*>(key.primary):nullptr;
        if(extent_access_selected(key.primary)||extent_access_selected(entity))return false;
        if(f&&extent_returns_.contains(primary)&&!record_formations_.contains(c))
            return extent_result(key,c,primary);
        if(extent_projections_.contains(primary)||(f&&extent_projections_.contains(f->pattern)))return false;
        if(!extent_bases_.empty()&&f&&extent_bases_.contains(f->specialization_location))
            return extent_base_instance(key,c,primary);
        if(fixed_storages_.contains(primary))return fixed_storage_instance(key,c,primary);
        if(!shape_primary(primary))return !f||!shape_primary(f->pattern);
        if(integer_specializations_.contains(c))return f&&f->pattern==primary&&key.count==1&&key.arguments&&
            same_type(key.arguments[0],f->arguments[0]);
        if(!c||!f||f->role!=TemplateRole::Specialization||!f->dependent||
           f->pattern!=primary||f->partial||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->alias_stand_in||f->definition||f->definition_parameters||
           f->definition_state!=FactState::NotStarted||c->complete||c->scope||c->layout!=FactState::NotStarted||
           c->owner!=primary->owner||c->name!=primary->name||!checked_type(c->type)||ClassOf(c->type)!=c||
           !key.arguments||f->argument_count!=primary->templ->head->count||!f->arguments)return false;
        if(primary==concepts_.base&&f->specialization_location==concepts_.base_location)
            return derived_formation(key,c,false);
        if(primary==concepts_.convertible&&f->specialization_location==concepts_.convertible_location)
            return derived_formation(key,c,true);
        if(c==comparison_.conversion&&comparison_.next==Comparison::Done) {
            if((comparison_.seen&1024)||key.count!=1||key.arguments[0]!=comparison_.second||
               key.arguments[0]!=f->arguments[0])return false;
            comparison_.seen|=1024;
            return true;
        }
        if(shape_delegates_.contains(c)) {
            // The semantic cache also retains the key written without an
            // empty trailing pack. Check every supplied argument in either key.
            if(key.count!=f->argument_count&&!(key.count==1&&f->argument_count==2&&
               primary->templ->head->trailing_pack==1&&f->arguments[1]->kind==TypeKind::Pack&&
               !f->arguments[1]->param_count))return false;
            for(uint32_t i=0;i<key.count;++i)
                if(!same_type(f->arguments[i],key.arguments[i]))return false;
            return true;
        }
        if(!forwarded_shapes_.contains(primary)||key.count!=f->argument_count)return false;
        for(uint32_t i=0;i<key.count;++i) {
            const auto* p=primary->templ->head->parameters[i];
            const auto* arg=f->arguments[i];
            if(!same_type(arg,key.arguments[i]))return false;
            if(p->pack) {
                if(arg->kind!=TypeKind::Pack||arg->param_count!=1||!arg->params||!arg->params[0]||
                   arg->params[0]->kind!=TypeKind::Expansion||!checked_type(arg->params[0]))return false;
                arg=arg->params[0]->element;
            }
            if(!same_type(arg,p->type))return false;
        }
        return true;
    }
    static bool shape_forward_arg(const TemplateArgument& arg,const TemplateParameterEntity* p) {
        if(!p->pack)return selector_written_type_arg(arg,p->name);
        if(!arg.pack)return !arg.expression&&shape_pack_operand(arg.type,p->name);
        auto written=arg;
        written.pack=false;
        return selector_written_type_arg(written,p->name);
    }

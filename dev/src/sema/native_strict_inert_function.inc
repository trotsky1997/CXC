// SPDX-License-Identifier: Apache-2.0
// Exact declaration-only function templates. None may enter the ordinary
// template, function definition or checked runtime body sets.
    bool inert_function_template(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||!t.declaration||t.declaration->kind!=DeclKind::Function||
           !t.parameters||!t.parameters->parameters.size||t.parameters->parameters.size>3)return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* b=d.declared;
        const auto* f=function(b);
        const bool extent=f&&f->is_operator&&!extent_readers_.empty()&&t.parameters->parameters.size==2;
        const bool bit_cast=TemplateConstraint(t)&&!extent&&t.parameters->parameters.size==2;
        if(TemplateConstraint(t)&&!extent&&!bit_cast)return false;
        if(!f||!f->is_constexpr||f->is_consteval||!f->templated||f->member||f->instantiated||
           f->primary||PatternOf(f)||ArgumentsOf(f)||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->instantiation!=FactState::NotStarted||!f->defined||f->unanalyzed_body||
           f->definition_location!=d.location+1||!f->inline_member||!f->is_inline||f->deleted||
           f->used||f->definition_demanded||f->demand_node||
           f->demands||f->last_demand||f->constraint_predicate||
           graph_.throw_specification(f)||
           f->internal_linkage||f->c_linkage||f->builtin!=BuiltinFunction::None||!explicit_abi_supported(f)||
           f->owner!=owner||!f->name||b->name!=f->name||b->kind!=BindingKind::Function||
           b->declared_in!=owner||b->introduced_by_using||b->hidden||b->invisible||!same_type(b->type,f->type))return false;
        if(endpoint(t,d,f))return true;
        const bool conversion=f&&sequence_.phase==Sequence::Complete&&!extent_readers_.empty()&&
            f->type&&f->type->element==analyzer_.auto_placeholder()&&
            f->type->param_count&&f->type->params&&f->type->params[0]&&reference(f->type->params[0])&&
            f->type->params[0]->element&&f->type->params[0]->element->kind==TypeKind::Array;
        const auto* h=HeadOf(f);
        const auto* scope=f->template_parameters;
        if(!h||h->count!=t.parameters->parameters.size||(!conversion&&h->trailing_pack!=h->count)||!h->parameters||f->templ->trailing_result||
           f->templ->definition_type||!scope||scope->parent!=owner||!f->scope||
           f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||f->scope->parent!=scope)return false;
        if(conversion)return extent_conversion(t,d,f,h);
        if(h->count==3)return !extent_readers_.empty()&&extent_access(t,d,f,h);
        if(extent)return extent_comparison(t,d,f,h);
        if(bit_cast||(h->count==1&&t.parameters->parameters[0]&&
                     t.parameters->parameters[0]->kind==TemplateParameterKind::ConstrainedType))
            return bit_function(t,d,f,h);
        if(h->count==2&&t.parameters->parameters[0]&&
           t.parameters->parameters[0]->kind==TemplateParameterKind::ConstrainedType) {
            const auto previous=comparison_;
            if(comparison_function(t,d,f,h))return true;
            comparison_=previous;
            return false;
        }
        const bool iterator=!f->exception_spec&&!f->nothrow;
        const bool replace=f->noexcept_pending;
        if(replace) {
            if(h->count!=2||!f->exception_spec||f->nothrow||f->default_arguments||!h->parameters[0])return false;
        }else if(iterator) {
            if(iterator_traits_.empty()&&element_aliases_.empty())return false;
        }else if(h->count!=1||!f->exception_spec||!f->nothrow||f->default_arguments)return false;
        for(uint32_t i=0;i<h->count;++i)
            if(!selector_type_head(t.parameters->parameters[i],h->parameters[i],scope,i,false,
                   h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr,
                   replace&&i?h->parameters[0]->name:nullptr)||
               h->parameters[i]->owner!=scope)return false;
        const auto* entry=graph_.names.find(owner,f->name);
        bool found=false;
        for(const auto* n=entry?entry->functions:nullptr;n;n=n->next) {
            if(!step(t.location))return false;
            if(function(n->binding)!=f)continue;
            if(found||n->binding!=b)return false;
            found=true;
        }
        if(!found)return false;
        const ConstraintPredicate* predicate=nullptr;
        if(!NativeStrictTemplateAudit::constraint(analyzer_,f,predicate))return false;
        if(replace) {
            if(f->is_operator||predicate||!direct_exchange(d,f,h))return false;
            ++out_.lookup_identity_checks;
            return true;
        }
        if(!iterator&&!predicate&&!integral_aliases_.empty()&&integral_signature(d,f,h->parameters[0])) {
            ++out_.lookup_identity_checks;
            return true;
        }
        if(f->is_operator)return false;
        if(iterator) {
            if(predicate)return false;
            if(!element_aliases_.empty()&&f->type->element==analyzer_.auto_placeholder()) {
                if(!checked_factory(d,f,h))return false;
            }else if(iterator_traits_.empty()||!iterator_algorithm(d,f,h))return false;
        }else if(predicate) {
            if(!exchange_signature(d,f,h->parameters[0],predicate))return false;
        }else if(f->type->param_count==2) {
            if(!direct_exchange(d,f,h))return false;
        }else if(f->type->element&&f->type->element->kind==TypeKind::LValueReference) {
            if(!const_view(d,f,h->parameters[0]))return false;
        }else if(!cast_signature(d,f,h->parameters[0]))return false;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool default_observer_demand(const FunctionEntity* f) const {
        return !default_probes_.empty()&&(default_probes_.contains(f)||
            default_probes_.contains(f->primary)||default_probes_.contains(PatternOf(f)));
    }
    bool inert_function_demand(const FunctionEntity* f) const {
        return fold_related(f)||vec_demand(f)||cursor_demand(f)||access_demand(f)||loan_demand(f)||extent_access_demand(f)||range_.selected(f)||invocation_demand(f)||default_observer_demand(f)||(!inert_functions_.empty()&&(inert_functions_.contains(f)||
            inert_functions_.contains(f->primary)||inert_functions_.contains(PatternOf(f))));
    }
    bool audit_inert_functions() {
        if(!pending_const_views_.empty()) {
            unknown(UINT32_MAX,"missing matching deleted rvalue overload for const view");return false;
        }
        if(sequence_.phase!=Sequence::Initial&&sequence_.phase!=Sequence::Complete) {
            unknown(UINT32_MAX,"incomplete declaration-only bounded integer sequence");return false;
        }
        if(comparison_.next!=Comparison::Less&&comparison_.next!=Comparison::Done) {
            unknown(UINT32_MAX,"incomplete declaration-only integer comparison");return false;
        }
        if(!audit_dormant_concepts())return false;
        if(!complete_tags()) {
            unknown(UINT32_MAX,"incomplete or demanded dispatch tag declaration");return false;
        }
        if(!cursor_finish()) {
            unknown(UINT32_MAX,"incomplete or demanded declaration-only cursor family");return false;
        }
        if(!projection_finish()) {
            unknown(UINT32_MAX,"incomplete family of dormant scalar projections");
            return false;
        }
        if(!callable_finish()) {
            unknown(UINT32_MAX,"incomplete or demanded callable declarations");return false;
        }
        if(!access_finish()) {
            unknown(UINT32_MAX,"unproved endpoint overload set or extra dependent access");return false;
        }
        // A positional dependent key is also seen for the converting
        // constructor. Only a wholly unused provisional wrapper can be
        // reassigned to a proved allocator definition.
        if(alloc_.type&&forwards_.contains(alloc_.type)) {
            auto it=element_steps_.find(alloc_.type);
            if(it!=element_steps_.end()) {
                const auto& r=it->second;
                if(r.role!=ElementRole::Wrapper||r.member||r.formation||r.projections||r.remove_ref||r.alternate) {
                    unknown(UINT32_MAX,"allocation policy also used as a reference wrapper");return false;
                }
                element_steps_.erase(it);
            }
        }
        if(!complete_elements()) {
            unknown(UINT32_MAX,"incomplete declaration-only element transformation");return false;
        }
        if(!forwards_.transfer_position(stream_.primary)) {
            unknown(UINT32_MAX,"unproved completion of a stream position template");
            return false;
        }
        if(!forwards_.transfer_allocator()) {
            unknown(UINT32_MAX,"unproved definition or request of a forward-declared allocation policy");
            return false;
        }
        if(!audit_numeric_traits()) {
            unknown(UINT32_MAX,"missing numeric trait definition or storage demand");return false;
        }
        if(!fold_.pattern&&access_.methods.empty()&&!decimal_.primary&&!forwards_.active()&&concepts_.identities.empty()&&sequence_.phase==Sequence::Initial&&!range_.active()&&dispatch_tags_.empty()&&element_steps_.empty()&&numeric_primaries_.empty()&&inert_functions_.empty()&&default_probes_.empty()&&inert_class_templates_.empty()&&
           iterator_traits_.empty()&&integral_guards_.empty()&&!has_shape_declarations())return true;
        if(!audit_pair_patterns()||!audit_integer_maps()||!audit_invocations())return false;
        for(const auto& [primary,projection]:enum_selectors_) {
            const auto loc=primary->templ->definition->location;
            if(!step(loc))return false;
            if(!projection) {
                unknown(loc,"missing checked enumeration transform specialization");return false;
            }
        }
        for(const auto& [primary,projection]:iterator_traits_) {
            if(!step(primary->templ->definition->location))return false;
            if(!projection.partial) {
                unknown(primary->templ->definition->location,"missing checked pointer specialization of iterator traits");return false;
            }
        }
        if(projections_.primary||callable_.owner||forwards_.active()||sequence_.list||!inert_class_templates_.empty()||!iterator_traits_.empty()||has_shape_declarations())
        for(const auto* cls:analyzer_.explicit_class_instantiations()) {
            if(!step(UINT32_MAX))return false;
            if(sequence_.list&&cls&&(sequence_primary(cls)||(cls->templ&&sequence_primary(cls->templ->pattern)))) {
                unknown(UINT32_MAX,"explicit instantiation of declaration-only bounded integer sequence");return false;
            }
            if(cls&&(shape_primary(cls)||(cls->templ&&shape_primary(cls->templ->pattern)))) {
                unknown(UINT32_MAX,"explicit instantiation of a declaration-only shape predicate");return false;
            }
            if(cls&&(iterator_traits_.contains(cls)||(cls->templ&&iterator_traits_.contains(cls->templ->pattern)))) {
                unknown(UINT32_MAX,"explicit instantiation of type-only iterator traits");return false;
            }
            if(!cls||projection_class(cls)||callable_class(cls)||borrowed_family(cls)||forwards_.contains(cls)||unit_family_class(cls)||view_family(cls)||inert_class_templates_.contains(cls)||(cls->templ&&inert_class_templates_.contains(cls->templ->pattern))) {
                unknown(UINT32_MAX,"explicit instantiation of a declaration-only class template");return false;
            }
        }
        if(!default_probes_.empty()||!inert_shape_values_.empty())for(const auto* v:analyzer_.demanded_variables()) {
            if(!step(UINT32_MAX))return false;
            if(v&&shape_value_demand(v)) {
                unknown(UINT32_MAX,"storage demand on a declaration-only shape predicate");return false;
            }
            if(!v||default_probes_.contains(v)||(v->templ&&default_probes_.contains(v->templ->pattern))) {
                unknown(UINT32_MAX,"storage demand on a declaration-only default probe");return false;
            }
        }
        for(const auto& [f,pattern]:inert_functions_) {
            if(!step(f->definition_location-1))return false;
            if(pattern.role==InertRole::BitAlgorithm) {
                if(!bits_.seen||definitions_.contains(f)||template_patterns_.contains(f)||
                   (HeadOf(f)->count==1&&(!bits_.predicate||f->owner!=bits_.predicate->owner))) {
                    unknown(UINT32_MAX,"invalid declaration-only bit algorithm identity");return false;
                }
            }else if(pattern.role==InertRole::Comparison) {
                const bool valid=pattern.transform?extent_readers_.contains(pattern.transform)&&
                    inert_class_templates_.contains(pattern.transform):comparison_.next==Comparison::Done;
                if(!valid||definitions_.contains(f)||template_patterns_.contains(f)) {
                    unknown(UINT32_MAX,"invalid declaration-only integer comparison identity");return false;
                }
            }else if(pattern.view()) {
                if(definitions_.contains(f)||template_patterns_.contains(f)) {
                    unknown(UINT32_MAX,"invalid declaration-only const view identity");return false;
                }
            }else if(pattern.role==InertRole::Factory) {
                if(!inert_class_templates_.contains(pattern.transform)||!element_steps_.contains(pattern.projection)||
                   !element_steps_.at(pattern.projection).alternate||definitions_.contains(f)||template_patterns_.contains(f)) {
                    unknown(f->definition_location-1,"invalid declaration-only factory identity");return false;
                }
            }else if(pattern.integral()) {
                if(!integral_guards_.contains(pattern.transform)||definitions_.contains(f)||template_patterns_.contains(f)) {
                    unknown(f->definition_location-1,"invalid declaration-only integral projection identity");return false;
                }
            }else if(pattern.iterator()) {
                if(!iterator_traits_.contains(pattern.projection)||definitions_.contains(f)||template_patterns_.contains(f)) {
                    unknown(f->definition_location-1,"invalid declaration-only iterator operation identity");return false;
                }
            }else if((!pattern.exchange()&&!transform_mask(pattern.transform,transform_lref|transform_rref))||
               definitions_.contains(f)||template_patterns_.contains(f)) {
                unknown(f->definition_location-1,pattern.exchange()?"invalid declaration-only exchange identity":
                    "invalid declaration-only reference cast identity");return false;
            }
        }
        for(const auto* f:analyzer_.explicit_instantiations()) {
            if(!step(UINT32_MAX))return false;
            if(fold_related(f)) {
                unknown(UINT32_MAX,"explicit instantiation of a declaration-only text recurrence");return false;
            }
            if(extent_access_demand(f)) {
                unknown(UINT32_MAX,"explicit instantiation of a declaration-only extent projection");return false;
            }
            if(f&&default_observer_demand(f)) {
                unknown(UINT32_MAX,"explicit instantiation of a declaration-only default probe observer");return false;
            }
            if(!f||inert_function_demand(f)) {
                if(f&&f->primary&&inert_functions_.contains(f->primary)&&inert_functions_.at(f->primary).iterator()) {
                    unknown(UINT32_MAX,"explicit instantiation of a declaration-only iterator operation");return false;
                }
                if(f&&f->primary&&inert_functions_.contains(f->primary)&&inert_functions_.at(f->primary).integral()) {
                    unknown(UINT32_MAX,"explicit instantiation of a declaration-only integral projection");return false;
                }
                if(f&&f->primary&&inert_functions_.contains(f->primary)&&
                   inert_functions_.at(f->primary).role==InertRole::Comparison&&inert_functions_.at(f->primary).transform) {
                    unknown(UINT32_MAX,"explicit instantiation of a declaration-only extent comparison");return false;
                }
                const bool exchange=f&&f->primary&&inert_functions_.contains(f->primary)&&
                    inert_functions_.at(f->primary).exchange();
                unknown(UINT32_MAX,exchange?"explicit instantiation of a declaration-only exchange template":
                    "explicit instantiation of a declaration-only reference cast template");return false;
            }
        }
        const FunctionEntity* selected=nullptr;
        const VariableEntity* probe=nullptr;
        const ClassEntity* instance=nullptr;
        bool valid_tag=true,valid_elements=true,valid_traits=true,valid_guard=true,valid_shape=true;
        bool valid_loan=true,valid_unique=true,valid_shared=true;
        bool valid_range=true,valid_sequence=true,valid_forward=true,valid_slot=true,valid_allocator=true,valid_optional=true;
        const auto check_traits=[&](const SpecializationKey& key,const Entity* entity) {
            bool adapter=false;
            if(!vec_instance(key,entity,adapter)){valid_traits=false;return false;}
            if(!adapter&&!cursor_instance(key,entity)){valid_traits=false;return false;}
            if(sh_.array&&!sh_instance(key,entity)){valid_shared=false;return false;}
            if(up_.callback&&!up_instance(key,entity)){valid_unique=false;return false;}
            if(!fold_instance(key,entity)||!projection_instance(key,entity)||!callable_instance(key,entity)||!algorithm_specialization(key,entity)){valid_loan=false;return false;}
            if(access_demand(key.primary)||access_demand(entity)){valid_loan=false;return false;}
            if(opt_.primary&&opt_specialization(key,entity)){valid_optional=false;return false;}
            if(!wide_string_instance(key,entity)){valid_forward=false;return false;}
            if(!string_instance(key,entity)){valid_forward=false;return false;}
            if(!alloc_instance(key,entity)){valid_allocator=false;return false;}
            if(slot_specialization(key,entity)){valid_slot=false;return false;}
            bool opaque_source=false;
            if(!loan_formation(key,entity,opaque_source)){valid_loan=false;return false;}
            valid_forward=view_instance(key,entity,opaque_source);
            valid_sequence=!sequence_.list||sequence_instance(key,entity);
            valid_range=!range_.active()||range_.specialization(key,entity);
            valid_tag=tag_instance(key,entity);
            valid_elements=element_instance(key,entity);
            valid_traits=iterator_traits_.empty()||iterator_traits_instance(key,entity);
            valid_guard=integral_guards_.empty()||integral_guard_instance(key,entity);
            valid_shape=access_.requests.contains(entity)?access_key(key,entity):
                !has_shape_declarations()||shape_instance(key,entity);
            return valid_forward&&valid_sequence&&valid_range&&valid_tag&&valid_elements&&valid_traits&&valid_guard&&valid_shape&&
                (numeric_instance(key,entity)||comparison_limits(key,entity));
        };
        // The raw owner's dependent array guard is also a checked unary
        // predicate. Route it through the same exact cache reconciliation,
        // without changing the independent optional inventory.
        NativeStrictTemplateAudit::Formations owner_forms;
        if(up_.guard||sh_.array||vec_.array)owner_forms=opt_.forms;
        if(vec_.array&&!owner_forms.emplace(vec_.array,1).second) {
            unknown(UINT32_MAX,"overlapping dependent array predicates");
            return false;
        }
        for(const auto& [guard,repeats]:sh_.guards)
            if(!owner_forms.emplace(guard,repeats).second) {
                unknown(UINT32_MAX,"overlapping dependent shared ownership guards");
                return false;
            }
        if(up_.guard) {
            if(!owner_forms.emplace(up_.guard,2).second) {
                unknown(UINT32_MAX,"overlapping dependent ownership guards");
                return false;
            }
        }
        if(!NativeStrictTemplateAudit::none_selected(analyzer_,inert_functions_,default_probes_,inert_class_templates_,record_formations_,
                                                     (up_.guard||sh_.array||vec_.array)?owner_forms:opt_.forms,
                                                     budget_,selected,probe,instance,check_traits,inline_instances_,
                                                     binary_.checked_bits)) {
            if(!valid_shared)unknown(UINT32_MAX,"shared ownership request requires a separate lifetime proof");
            else if(!valid_unique)unknown(UINT32_MAX,"unique ownership request requires a separate lifetime proof");
            else if(!valid_loan)unknown(UINT32_MAX,"additional or demanded borrowed-range specialization");
            else if(!valid_optional)unknown(UINT32_MAX,"specialization of a declaration-only conditional owner member");
            else if(!valid_allocator)unknown(UINT32_MAX,"allocator specialization requires an independent storage and lifetime proof");
            else if(!valid_slot)unknown(UINT32_MAX,"unproved inline storage specialization requires a lifetime check");
            else if(!valid_forward)unknown(UINT32_MAX,"unaccounted specialization of a declaration-only opaque template");
            else if(!valid_sequence)unknown(UINT32_MAX,"specialization of declaration-only bounded integer sequence");
            else if(!valid_tag)unknown(UINT32_MAX,"specialization of declaration-only dispatch tag");
            else if(!valid_elements)unknown(UINT32_MAX,"specialization outside declaration-only element transformation");
            else if(!valid_range)unknown(UINT32_MAX,"specialization outside checked iterator range declarations");
            else if(!valid_traits)unknown(UINT32_MAX,"specialization outside type-only iterator traits");
            else if(!valid_guard)unknown(UINT32_MAX,"specialization outside declaration-only integral selector");
            else if(!valid_shape)unknown(UINT32_MAX,"specialization outside dependent type predicate forwarding");
            else if(instance)unknown(instance->templ->definition->location,"specialization of a declaration-only class template");
            else if(probe)unknown(probe->templ->location,"specialization of a declaration-only default probe or observer");
            else if(selected&&inert_functions_.at(selected).role==InertRole::BitAlgorithm)
                unknown(UINT32_MAX,"specialization of a declaration-only bit algorithm");
            else if(selected&&inert_functions_.at(selected).role==InertRole::Comparison)
                unknown(UINT32_MAX,inert_functions_.at(selected).transform?
                    "specialization of a declaration-only extent comparison":
                    "specialization of a declaration-only integer comparison");
            else if(selected&&inert_functions_.at(selected).view())
                unknown(UINT32_MAX,"specialization of a declaration-only const view");
            else if(selected)unknown(selected->definition_location-1,inert_functions_.at(selected).role==InertRole::Factory?
                "specialization of a declaration-only factory":inert_functions_.at(selected).integral()?
                "specialization of a declaration-only integral projection":inert_functions_.at(selected).iterator()?
                "specialization of a declaration-only iterator operation":inert_functions_.at(selected).exchange()?
                "specialization of a declaration-only exchange template":
                "specialization of a declaration-only reference cast template");
            else unknown(UINT32_MAX,"cannot complete bounded template specialization audit");
            return false;
        }
        if(comparison_.next==Comparison::Done&&comparison_.seen!=2047) {
            unknown(UINT32_MAX,"missing dependent integer comparison formation");return false;
        }
        if(!numeric_projections_.empty()) {
            unknown(UINT32_MAX,"unverified projection of arithmetic traits");return false;
        }
        if(!fold_finish()) {
            unknown(UINT32_MAX,"incomplete or demanded declaration-only text recurrence");
            return false;
        }
        if(projections_.claims||callable_.claims||!access_.requests.empty()||(alg_.test&&alg_.actual!=0x38u)) {
            unknown(UINT32_MAX,"missing range formation during specialization audit");return false;
        }
        if(!loan_finish()) {
            unknown(UINT32_MAX,"missing borrowed-range declaration or dependent request");return false;
        }
        if(!extent_projection_complete()) {
            unknown(UINT32_MAX,"incomplete extent projection or missing dependent base");return false;
        }
        if(!fixed_storage_complete()) {
            unknown(UINT32_MAX,"incomplete fixed storage specialization proof");return false;
        }
        if(!complete_concepts())return false;
        for(const auto& [alias,requests]:sequence_.requests) {
            if(!step(UINT32_MAX)||requests>=UINT8_MAX||requests!=alias->head->alias_requests) {
                unknown(UINT32_MAX,"unverified use of declaration-only bounded integer sequence");return false;
            }
        }
        if(!sequence_.expected.empty()||!sequence_.stages.empty()) {
            unknown(UINT32_MAX,"missing dependent bounded integer sequence formation");return false;
        }
        return true;
    }

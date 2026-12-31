// SPDX-License-Identifier: Apache-2.0
// A single dependent empty-list requirement. The two primaries must be
// adjacent, and neither acquires a value, body, storage or specialization.
    bool probe_head(const TemplateDecl& t,const TemplateHead* h,const Scope* scope,const Scope* owner) {
        return t.kind==DeclKind::Template&&t.parameters&&t.parameters->parameters.size==1&&
            !TemplateConstraint(t)&&h&&h->count==1&&h->trailing_pack==1&&h->parameters&&
            NativeStrictTemplateAudit::unconstrained(analyzer_,h)&&scope&&scope->parent==owner&&
            selector_type_head(t.parameters->parameters[0],h->parameters[0],scope,0,false,
                h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr)&&
            h->parameters[0]->owner==scope;
    }
    static bool probe_name(const Declarator* d,const Binding* b,const Scope* owner,bool observer) {
        return d&&!d->abstract&&!d->nested&&!d->attributes&&d->pack==PackPosition::None&&
            d->pointers.empty()&&d->suffixes.size==(observer?1u:0u)&&!d->c_prototype_star&&
            !d->c_nested_type_attributes&&b&&b->declared_in==owner&&!b->introduced_by_using&&
            !b->hidden&&!b->invisible&&b->name&&expected_param_name(d->name,b->name);
    }
    // The preceding declaration has independently passed the ordinary
    // function-template head checks, without merging a redeclaration.
    const FunctionEntity* probe_observer(const TemplateDecl& t,const Scope* owner,const Binding* variable) {
        const auto& d=static_cast<const SimpleDecl&>(*t.declaration);
        if(d.attributes||d.decomposition||d.specifiers.size!=1||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_VOID||d.declarators.size!=1)return nullptr;
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* f=function(b);
        if(x.initializer||!probe_name(x.declarator,b,owner,true)||b->ordinal>=variable->ordinal||
           !f||f->name!=b->name||f->owner!=owner||!template_patterns_.contains(f)||template_patterns_.at(f)||
           !probe_head(t,HeadOf(f),f->template_parameters,owner)||f->templ->trailing_result||f->templ->definition_type||
           f->defined||f->definition_location||f->scope||f->body||f->unanalyzed_body||f->used||
           f->definition_demanded||f->demand_node||f->demands||f->last_demand||f->default_arguments||
           f->constraint_predicate||f->is_operator||f->is_inline||f->deleted||f->internal_linkage||f->c_linkage||
           f->exception_spec||f->nothrow||f->noexcept_pending||graph_.throw_specification(f)||
           f->builtin!=BuiltinFunction::None||!explicit_abi_supported(f)||PatternOf(f)||ArgumentsOf(f)||
           f->explicit_instantiation||f->extern_instantiation||f->instantiation!=FactState::NotStarted)return nullptr;
        const ConstraintPredicate* constraint=nullptr;
        if(!NativeStrictTemplateAudit::constraint(analyzer_,f,constraint)||constraint)return nullptr;
        const auto* entry=graph_.names.find(owner,b->name);
        if(!entry||entry->value!=b||entry->type||entry->tag||!entry->functions||
           entry->functions->binding!=b||entry->functions->next)return nullptr;
        const auto* p=HeadOf(f)->parameters[0];
        const auto* type=f->type;
        if(!same_type(type,b->type)||!same_type(type,f->signature)||type->kind!=TypeKind::Function||
           type->target!=target_model::Target::Linux||type->cv||type->variadic||type->param_count!=1||
           !type->params||!checked_type(type->element)||!IsVoid(type->element)||type->element->cv)return nullptr;
        const auto* ref=type->params[0];
        if(!checked_type(ref)||ref->kind!=TypeKind::LValueReference||ref->cv||!checked_type(ref->element)||
           ref->element->cv!=kConst||!same_type(ref->element->unqualified,p->type))return nullptr;
        const auto& suffix=x.declarator->suffixes[0];
        const auto* params=f->parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||!suffix.qualifiers.empty()||!params||
           suffix.parameters!=params||params->has_defaults||params->ellipsis||params->parameters.size!=1)return nullptr;
        const auto* arg=params->parameters[0];
        if(!arg||arg->default_argument||arg->explicit_object||arg->specifiers.size!=2||
           arg->specifiers[0].kind!=DeclSpecKind::Keyword||arg->specifiers[0].keyword!=TokenKind::KW_CONST||
           arg->specifiers[1].kind!=DeclSpecKind::Name||!expected_param_name(arg->specifiers[1].name,p->name))return nullptr;
        const auto* q=arg->declarator;
        if(!q||q->name||q->abstract||q->nested||q->attributes||q->pack!=PackPosition::None||
           q->c_prototype_star||q->c_nested_type_attributes||q->pointers.size!=1||!q->suffixes.empty())return nullptr;
        const auto& ptr=q->pointers[0];
        return ptr.kind==TokenKind::OP_AMP&&!ptr.alternative&&!ptr.class_name&&ptr.cv.empty()&&!ptr.atomic?f:nullptr;
    }
    bool probe_requirement(const RequiresExpr& r,const VariableEntity* v,const FunctionEntity* f) {
        // These are the analyzer's original dependent facts. Never run
        // satisfaction, synthesize an overload result or infer true/false.
        const auto* facts=r.facts;
        if(!facts||facts->flags!=kValueDependentUse||facts->category!=ValueCategory::PRValue||
           facts->entity||facts->conversion||!same_type(facts->type,v->type->unqualified)||
           r.parameters||r.pattern_parameters||!r.parameter_packs.empty()||r.requirements.size!=1)return false;
        const auto& req=r.requirements[0];
        const auto* expr=req.expression;
        if(req.kind!=RequirementKind::Simple||req.is_noexcept||req.type||req.return_constraint||
           !expr||expr->kind!=ExprKind::Call||expr->facts||expr->adl_only)return false;
        const auto& call=static_cast<const CallExpr&>(*expr);
        const auto* callee=call.callee;
        if(!callee||callee->kind!=ExprKind::Id||callee->facts||callee->adl_only||call.arguments.size!=1)return false;
        const auto* name=static_cast<const IdExpr&>(*callee).name;
        if(!name||name->global||name->typename_keyword||name->dependent_qualifier||name->components.size!=1)return false;
        const auto& id=name->last();
        const auto* p=v->templ->head->parameters[0];
        if(id.kind!=NameComponentKind::Identifier||id.template_keyword||id.identifier!=f->name||
           !id.has_arguments||id.arguments.size!=1||graph_.names.find(v->templ->parameters,f->name)||
           !selector_written_type_arg(id.arguments[0],p->name))return false;
        const auto* arg=call.arguments[0];
        if(!arg||arg->kind!=ExprKind::BracedInit||arg->facts)return false;
        const auto& list=static_cast<const BracedInitList&>(*arg);
        return list.elements.empty()&&!list.trailing_comma&&!list.has_c_designators&&!list.designators&&
            list.c_designators.empty()&&!list.union_member&&!list.result_source;
    }
    bool inert_default_probe(const TemplateDecl& t,const Scope* owner,const TemplateDecl* previous) {
        if(!previous||summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||
           analyzer_.c_source()||!owner||owner->kind!=ScopeKind::Namespace||owner->directives||
           !t.declaration||t.declaration->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*t.declaration);
        if(d.attributes||d.decomposition||d.declarators.size!=1||d.specifiers.size!=3)return false;
        const TokenKind spec[]={TokenKind::KW_INLINE,TokenKind::KW_CONSTEXPR,TokenKind::KW_BOOL};
        for(unsigned i=0;i<3;++i)
            if(d.specifiers[i].kind!=DeclSpecKind::Keyword||d.specifiers[i].keyword!=spec[i])return false;
        const auto& x=d.declarators[0];
        const auto* init=x.initializer;
        const auto* b=x.declared;
        if(!probe_name(x.declarator,b,owner,false)||b->kind!=BindingKind::Variable||
           !b->entity||b->entity->kind!=EntityKind::Variable||!init||init->kind!=InitializerKind::Assign||
           !init->arguments.empty()||!init->expression||init->expression->kind!=ExprKind::Requires)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* entry=graph_.names.find(owner,b->name);
        if(!entry||entry->value!=b||entry->type||entry->tag||entry->functions||v->owner!=owner||
           v->name!=b->name||!const_bool(v->type)||!same_type(v->type,b->type)||!v->defined||!v->is_inline||
           !v->is_constexpr||v->constant!=ConstantState::Unknown||v->constructor||v->is_static||v->member||
           v->is_extern||v->is_thread_local||v->internal_linkage||v->c_linkage||v->is_mutable||v->is_constinit||
           v->alignment_request||graph_.asm_label(v)||graph_.object_alias_index.find(v)!=PointerMap::kMissing)return false;
        const auto* facts=v->templ;
        if(!facts||facts->pattern||facts->binding||facts->state!=FactState::NotStarted||facts->demanded||
           facts->explicit_definition||facts->definition_ordinal||facts->auto_cv||facts->auto_type||facts->bound||
           facts->partials||facts->next_partial||facts->partial_positions||facts->arguments||facts->argument_count||
           facts->initializer!=init||facts->location!=x.declarator->location||facts->scope!=facts->parameters||
           !probe_head(t,facts->head,facts->parameters,owner))return false;
        const auto* observer=probe_observer(*previous,owner,b);
        if(!observer||!probe_requirement(static_cast<const RequiresExpr&>(*init->expression),v,observer)||
           default_probes_.contains(v)||default_probes_.contains(observer))return false;
        template_patterns_.erase(observer);
        default_probes_.emplace(observer,v);
        default_probes_.emplace(v,v);
        out_.lookup_identity_checks+=2;
        return true;
    }

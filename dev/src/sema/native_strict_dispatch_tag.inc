// SPDX-License-Identifier: Apache-2.0
// Empty dispatch tags, distinct from aggregate classes or type-only tags.
// One explicit defaulted constructor and one matching inline constexpr
// definition. For a template both must remain dependent. For an object,
// the evaluator and a separate LowIR/ELF witness are both required.
    struct DispatchTag {
        const VariableEntity* variable=nullptr;
        const ClassEntity* formation=nullptr;
    };
    std::unordered_map<const ClassEntity*,DispatchTag> dispatch_tags_;
    std::unordered_set<const Entity*> dispatch_variables_;
    bool tag_mode(const Scope* owner) const {
        return !summaries_&&!unexpected_enrolled_&&!expected_provider_witness_&&!allocation_role_&&
            !analyzer_.c_source()&&owner&&owner->kind==ScopeKind::Namespace;
    }
    bool tag_constructor(const ClassEntity* c,const SpecialMemberDecl& d,bool pattern) {
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* fn=d.declarator;
        const auto* init=d.initializer;
        if(d.attributes||d.definition||d.body.body||d.body.try_block||d.body.ctor_initializer||d.body.reserved_call||
           d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_EXPLICIT||d.specifiers[0].operand||
           d.specifiers[1].kind!=DeclSpecKind::Keyword||d.specifiers[1].keyword!=TokenKind::KW_CONSTEXPR||
           !fn||fn->attributes||fn->abstract||fn->nested||fn->pack!=PackPosition::None||
           !fn->pointers.empty()||fn->suffixes.size!=1||fn->name!=d.name||!expected_param_name(d.name,c->name)||
           !init||init->kind!=InitializerKind::Default||init->expression||!init->arguments.empty())return false;
        if(!f||!b||b!=c->scope->bindings||b->next||b->kind!=BindingKind::Function||b->access!=Access::Public||
           b->declared_in!=c->scope||b->hidden||b->invisible||b->introduced_by_using||!binding_identity(b)||
           f->owner!=c->scope||f->name!=b->name||!f->constructor||!f->has_implicit_object()||f->is_virtual||
           !f->is_constexpr||f->is_consteval||!f->is_explicit||!f->defined||f->definition_location||!f->is_inline||
           f->body||f->scope||!f->defaulted||f->implicit||f->deleted||f->templated||f->instantiated||
           f->primary||PatternOf(f)||ArgumentsOf(f)||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->instantiation!=FactState::NotStarted||f->unanalyzed_body||f->used||
           f->definition_demanded||(pattern?bool(f->demand_node):!f->demand_node)||f->demands||f->last_demand||f->constraint_predicate||
           f->exception_spec||f->noexcept_pending||graph_.throw_specification(f)||
           f->default_arguments||!explicit_abi_supported(f))return false;
        const auto& s=fn->suffixes[0];
        const auto* type=f->type;
        return s.kind==DeclaratorSuffixKind::Function&&s.qualifiers.empty()&&s.parameters==f->parameters&&
            f->parameters&&!f->parameters->ellipsis&&!f->parameters->has_defaults&&f->parameters->parameters.empty()&&
            same_type(type,f->signature)&&type->kind==TypeKind::Function&&!type->cv&&!type->function_cv&&
            !type->variadic&&!type->param_count&&type->target==target_model::Target::Linux&&IsVoid(type->element)&&
            (pattern?!c->default_constructor:(c->default_constructor==f&&f->trivial&&f->nothrow));
    }
    bool tag_class(const ClassDecl& d,const Scope* owner,const TemplateDecl* td=nullptr) {
        if(!tag_mode(owner)||d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||w->attributes||w->storage||w->pack||
           w->members.size!=1||!w->members[0]||w->members[0]->kind!=DeclKind::SpecialMember||
           !plain_name(w->name)||w->name->qualified()||!w->bases.empty()||w->has_base_clause)return false;
        const auto* entry=graph_.names.find(owner,w->name->last().identifier);
        const auto* b=entry?entry->tag:nullptr;
        if(!b||!isolated_at(owner,b->ordinal)||entry->type!=b||entry->value||b->introduced_by_using||b->hidden||b->invisible||
           b->declared_in!=owner||!b->entity||b->entity->kind!=EntityKind::Class||!binding_identity(b))return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        if(c->owner!=owner||c->key!=w->key||c->name!=b->name||c->name!=w->name->last().identifier||
           !c->scope||c->scope->entity!=c||c->scope->kind!=ScopeKind::Class||c->scope->directives||c->storage||
           !c->complete||!c->empty||c->anonymous||c->dynamic||c->polymorphic||c->dependent_bases||
           c->members||c->member_count||c->last_member||!c->user_declared_constructor||c->inherits_constructors||
           c->copy_constructor||c->move_constructor||c->copy_assignment||c->move_assignment||
           c->implicit_default_constructor||c->has_conversion_functions||c->bases||c->last_base||c->base_count||
           c->pack||c->packed||c->may_alias||c->alignment_request||c->layout!=FactState::NotStarted||
           !checked_type(c->type)||ClassOf(c->type)!=c||c->type->cv||c->type->target!=target_model::Target::Linux||
           c->type->transparent_union()||!tag_constructor(c,static_cast<const SpecialMemberDecl&>(*w->members[0]),td!=nullptr))
            return false;
        const auto* dt=c->destructor;
        const auto* f=c->templ;
        if(td) {
            if(!IsClassTemplate(b)||dt||!f||f->role!=TemplateRole::Template||f->definition!=w||
               c->scope->parent!=f->definition_parameters||!probe_head(*td,f->head,f->definition_parameters,owner)||
               f->partials||f->partial_positions||f->pattern||f->explicit_specialization||f->explicit_instantiation||
               f->extern_instantiation||f->alias_stand_in)return false;
        }else if(b->kind!=BindingKind::Type||b->dependent||f||c->scope->parent!=owner||
                 !dt||dt->owner!=c->scope||!dt->implicit||!dt->trivial||dt->deleted||dt->used||
                 dt->definition_demanded||dt->demands||dt->demand_node)return false;
        if(!dispatch_tags_.emplace(c,DispatchTag{}).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool dependent_tag(const TemplateDecl& t,const VariableEntity* v,const Binding* b,const InitDeclarator& x,
                       const NameComponent& id,const ClassEntity* tag,const ClassEntity* cls) {
        const auto* f=v->templ;
        if(!f||f->pattern||f->binding||f->state!=FactState::NotStarted||f->demanded||f->explicit_definition||
           f->definition_ordinal||f->auto_cv||f->auto_type||f->bound||f->partials||f->next_partial||
           f->partial_positions||f->arguments||f->argument_count||f->initializer!=x.initializer||
           f->location!=x.declarator->location||f->scope!=f->parameters||!probe_head(t,f->head,f->parameters,v->owner)||
           v->constant!=ConstantState::Unknown||v->constructor||x.initializer->expression->facts)return false;
        const auto* p=f->head->parameters[0];
        const auto* form=cls->templ;
        return tag->templ&&tag->templ->definition_ordinal<b->ordinal&&form&&form->pattern==tag&&
            form->role==TemplateRole::Specialization&&form->argument_count==1&&form->arguments&&
            form->dependent&&!form->dependent_repeats&&!form->definition&&!form->definition_parameters&&
            form->definition_state==FactState::NotStarted&&!form->partial&&!form->alias_stand_in&&
            !form->explicit_specialization&&!form->explicit_instantiation&&!form->extern_instantiation&&
            !cls->complete&&!cls->scope&&!cls->members&&cls->layout==FactState::NotStarted&&
            id.has_arguments&&id.arguments.size==1&&form->specialization_location==id.location&&
            selector_written_type_arg(id.arguments[0],p->name)&&same_type(form->arguments[0],p->type)&&
            !graph_.names.find(f->parameters,id.identifier)&&
            analyzer_.existing_unary_class_specialization(tag,p->type)==cls;
    }
    bool tag_variable(const SimpleDecl& d,const Scope* owner,const TemplateDecl* td=nullptr,bool endpoint=false) {
        if((!endpoint&&dispatch_tags_.empty()&&!cursors_.api)||!tag_mode(owner)||d.attributes||d.decomposition||d.declarators.size!=1||
           d.specifiers.size!=3||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_INLINE||d.specifiers[1].kind!=DeclSpecKind::Keyword||
           d.specifiers[1].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[2].kind!=DeclSpecKind::Name)return false;
        const auto* n=d.specifiers[2].name;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1+unsigned(endpoint)||
           n->last().kind!=NameComponentKind::Identifier||n->last().template_keyword)return false;
        const auto& x=d.declarators[0];
        const auto* init=x.initializer;
        const auto* b=x.declared;
        if(!probe_name(x.declarator,b,owner,false)||!isolated_at(owner,b->ordinal)||b->kind!=BindingKind::Variable||!b->entity||
           b->entity->kind!=EntityKind::Variable||!init||init->kind!=InitializerKind::Braced||!init->arguments.empty()||
           !init->expression||init->expression->kind!=ExprKind::BracedInit||init->array_copy||init->parenthesized_aggregate||
           init->array_element)return false;
        const auto& list=static_cast<const BracedInitList&>(*init->expression);
        if(!list.elements.empty()||list.trailing_comma||list.has_c_designators||list.designators||
           !list.c_designators.empty()||list.union_member||list.result_source)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* entry=graph_.names.find(owner,b->name);
        if(!entry||entry->value!=b||entry->type||entry->tag||entry->functions||v->owner!=owner||
           v->name!=b->name||!checked_type(v->type)||v->type->kind!=TypeKind::Class||v->type->cv!=kConst||
           !same_type(v->type,b->type)||!v->defined||!v->is_inline||!v->is_constexpr||v->is_static||v->member||
           v->is_extern||v->is_thread_local||v->internal_linkage||v->c_linkage||v->is_mutable||v->is_constinit||
           v->initializer_pending||v->throwing_initializer||v->alignment_request||v->asm_gpr||graph_.symbol_attributes(v)||
           graph_.asm_label(v)||graph_.object_alias_index.find(v)!=PointerMap::kMissing)return false;
        const auto* cls=ClassOf(v->type);
        if(endpoint)return !td&&(access_.phase==34?algorithm_object_value(b,n,v,cls,list):
            access_value(b,n,v,cls,list));
        const auto* tag=cls&&td&&cls->templ?cls->templ->pattern:cls;
        if(!td&&cursors_.api==owner&&type_tags_.contains(tag))
            return cursor_sentinel(b,n,v,cls,list);
        const auto it=dispatch_tags_.find(tag);
        if(!tag||it==dispatch_tags_.end()||it->second.variable||tag->owner!=owner||
           tag->name!=n->last().identifier||!same_type(v->type->unqualified,cls->type))return false;
        if(td) {
            if(!dependent_tag(*td,v,b,x,n->last(),tag,cls))return false;
            it->second.formation=cls;
        }else {
            if(n->last().has_arguments||v->templ||tag->templ||v->constant!=ConstantState::Object||
               !list.facts||v->constructor!=tag->default_constructor)return false;
            // Object constants are published during analysis. Unlike scalar
            // Value, this query never manufactures a new evaluated result.
            const auto* value=analyzer_.evaluated_value(v);
            if(!value||value->kind!=ValueKind::Class||value->count||value->extra||
               !same_type(value->type,tag->type))return false;
            out_.inline_tags.push_back(v);
            ++out_.constant_value_checks;
        }
        it->second.variable=v;
        dispatch_variables_.insert(v);
        ++out_.lookup_identity_checks;
        return true;
    }
    bool tag_template(const TemplateDecl& td,const Scope* owner) {
        if(!td.declaration||td.kind!=DeclKind::Template||TemplateConstraint(td)||
           !td.parameters||td.parameters->parameters.size!=1)return false;
        if(td.declaration->kind==DeclKind::Class)
            return tag_class(static_cast<const ClassDecl&>(*td.declaration),owner,&td);
        return td.declaration->kind==DeclKind::Simple&&
            tag_variable(static_cast<const SimpleDecl&>(*td.declaration),owner,&td);
    }
    bool tag_instance(const SpecializationKey& key,const Entity* entity) {
        if(dispatch_tags_.empty())return true;
        if(dispatch_variables_.contains(key.primary))return false;
        if(key.primary->kind!=EntityKind::Class)return true;
        const auto it=dispatch_tags_.find(static_cast<const ClassEntity*>(key.primary));
        if(it==dispatch_tags_.end())return true;
        const auto* form=it->second.formation;
        return form&&form==entity&&key.count==1&&key.arguments==form->templ->arguments;
    }
    bool tag_demand(const VariableEntity* v) const {
        return v&&(dispatch_variables_.contains(v)||(v->templ&&dispatch_variables_.contains(v->templ->pattern)));
    }
    bool complete_tags() {
        if(dispatch_tags_.empty())return true;
        for(const auto& [c,row]:dispatch_tags_)
            if(!step(UINT32_MAX)||!row.variable||bool(c->templ)!=bool(row.formation))return false;
        // A trivial constructor still has a lexical call demand at its
        // definition's direct-list initializer. Require that exact root
        // for each emitted object and reject any tag edge from a body.
        std::size_t roots=0;
        const auto allowed=[&](const DemandList* node,bool root) {
            for(;node;node=node->next) {
                const auto* f=node->function;
                if(!f||!step(UINT32_MAX))return false;
                const auto* scope=f->owner;
                if(!scope||scope->kind!=ScopeKind::Class||!scope->entity||scope->entity->kind!=EntityKind::Class)continue;
                const auto* c=static_cast<const ClassEntity*>(scope->entity);
                if(!dispatch_tags_.contains(c))continue;
                if(!root||c->templ||c->default_constructor!=f||f->demand_node!=node||!node->call)return false;
                ++roots;
            }
            return true;
        };
        if(!allowed(graph_.root_demands,true)||roots!=out_.inline_tags.size())return false;
        for(const auto* f:out_.checked_functions)if(!f||!step(UINT32_MAX)||!allowed(f->demands,false))return false;
        for(const auto* v:analyzer_.demanded_variables())
            if(!v||!step(UINT32_MAX)||tag_demand(v))return false;
        for(const auto* c:analyzer_.explicit_class_instantiations())
            if(!c||!step(UINT32_MAX)||dispatch_tags_.contains(c)||(c->templ&&dispatch_tags_.contains(c->templ->pattern)))
                return false;
        return true;
    }

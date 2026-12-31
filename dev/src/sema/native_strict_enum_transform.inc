// SPDX-License-Identifier: Apache-2.0
// A value-gated type transformation. Bind the actual bool head, true
// partial, dependent builtin, resolved selector base and inherited alias.
// No underlying type query is issued on an unknown T.
    std::unordered_map<const ClassEntity*,const Identifier*> enum_selectors_,enum_wrappers_;
    bool enum_selector_candidate(const TemplateDecl& t,const Scope* owner) {
        const auto& params=t.parameters->parameters;
        if(params.size==1) {
            if(enum_selectors_.empty())return false;
        }else if(!params[1]||params[1]->kind!=TemplateParameterKind::NonType)return false;
        return params[0]&&params[0]->kind==TemplateParameterKind::Type&&type_only_bool_selector(t,owner);
    }
    bool enum_selector_class(const TemplateDecl& t,const Scope* owner,const ClassEntity* cls,
                             const Binding* tag,bool partial) {
        const auto* f=cls->templ;
        const auto* h=f->head;
        const auto* scope=f->definition_parameters;
        const auto* w=f->definition;
        const auto* p=h->parameters[0];
        if(cls->owner!=owner||scope->parent!=owner||tag->introduced_by_using||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           !selector_type_head(t.parameters->parameters[0],p,scope,0,false,
               h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr)||
           p->owner!=scope)return false;
        if(!partial) {
            if(tag->entity!=cls||!w->members.empty()||(h->defaults&&h->defaults[1])||
               (h->default_values&&h->default_values[1])||!selector_bool_head(t.parameters->parameters[1],
                  h->parameters[1],scope,true,1)||h->parameters[1]->owner!=scope||
               !enum_selectors_.emplace(cls,nullptr).second)return false;
            ++out_.type_only_selector_empty_primary_checks;
        }else {
            const auto* primary=f->pattern;
            auto it=enum_selectors_.find(primary);
            const auto& args=w->name->last().arguments;
            if(it==enum_selectors_.end()||it->second||tag->entity!=primary||primary->owner!=owner||
               !f->arguments||f->argument_count!=2||!selector_written_type_arg(args[0],p->name)||
               !same_type(f->arguments[0],p->type)||args[1].pack||args[1].type||!expected_true(args[1].expression)||
               !w->members[0]||w->members[0]->kind!=DeclKind::Alias||!step(w->members[0]->location))return false;
            const auto* value=f->arguments[1];
            if(!value||value->kind!=TypeKind::Value||value->entity||value->bound!=1||!checked_type(value)||
               !same_type(value->element,primary->templ->head->parameters[1]->value_type))return false;
            const auto& alias=static_cast<const AliasDecl&>(*w->members[0]);
            if(alias.attributes||!iterator_alias_binding(cls,alias.declared,alias.name)||
               !shape_transform_type(alias.type,alias.declared->type,p,GnuTrait::UnderlyingType,false,cls->scope))return false;
            it->second=alias.name;
            ++out_.type_only_template_alias_checks;
            ++out_.type_only_template_partial_checks;
        }
        if(!type_only_patterns_.insert(cls).second)return false;
        ++out_.type_only_template_checks;
        return true;
    }
    const ClassEntity* enum_predicate_operand(const Expr* expr,const Scope* owner,const Identifier* param) {
        const auto* n=expected_id(expr);
        if(!n||n->global||n->typename_keyword||n->components.size!=2)return nullptr;
        const auto& first=n->components[0];const auto& last=n->last();
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||
           first.arguments.size!=1||!selector_written_type_arg(first.arguments[0],param)||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments)return nullptr;
        const auto* entry=graph_.names.find(owner,first.identifier);
        const auto* tag=entry?entry->tag:nullptr;
        const auto* pred=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        const auto it=inert_shape_predicates_.find(pred);
        if(it==inert_shape_predicates_.end()||pred->owner!=owner||tag->declared_in!=owner||
           pred->name!=first.identifier||last.identifier!=trivial_copy_value_member(it->second))return nullptr;
        const auto* shape=pred->templ->definition;
        const auto* name=shape->bases[0].name;
        const auto* e=name->last().arguments[0].expression;
        return e&&e->kind==ExprKind::BuiltinTrait&&static_cast<const BuiltinTraitExpr*>(e)->trait==GnuTrait::IsEnum?
            pred:nullptr;
    }
    bool enum_wrapper(const ClassEntity* cls,const BaseSpecifier& wb) {
        const auto* n=wb.name;
        const auto& first=n->components[0];const auto& last=n->last();
        const auto* h=cls->templ->head;
        if(h->count!=1||first.kind!=NameComponentKind::Identifier||first.has_arguments||first.template_keyword||
           last.arguments.size!=2||last.arguments[1].type||last.arguments[1].pack||
           !selector_written_type_arg(last.arguments[0],h->parameters[0]->name))return false;
        const auto* predicate=last.arguments[1].expression;
        const auto* pred=enum_predicate_operand(predicate,cls->owner,h->parameters[0]->name);
        if(!pred||graph_.names.find(cls->templ->definition_parameters,first.identifier)||
           graph_.names.find(cls->templ->definition_parameters,pred->name))return false;
        const auto* entry=graph_.names.find(cls->owner,first.identifier);
        const auto* q=entry?entry->type:nullptr;
        if(!q||q->kind!=BindingKind::Namespace||q->declared_in!=cls->owner||q->introduced_by_using||
           !q->entity||q->entity->kind!=EntityKind::Namespace)return false;
        const auto* scope=static_cast<const NamespaceEntity*>(q->entity)->scope;
        if(!scope||scope->entity!=q->entity||scope->parent!=cls->owner)return false;
        const auto* e=graph_.names.find(scope,last.identifier);
        const auto* tag=e?e->tag:nullptr;
        const auto* type=graph_.logical_or_bases.find(&wb);
        const auto* c=type&&!type->cv?ClassOf(type):nullptr;
        const auto* f=c?c->templ:nullptr;
        const auto* primary=f?f->pattern:nullptr;
        const auto it=enum_selectors_.find(primary);
        if(it==enum_selectors_.end()||!it->second||!tag||!IsClassTemplate(tag)||primary->owner!=scope||
           tag->entity!=primary||tag->declared_in!=scope||primary->name!=last.identifier||!same_type(type,c->type)||
           f->argument_count!=2||!f->arguments||!f->dependent||f->role!=TemplateRole::Specialization||
           f->partial||f->alias_stand_in||f->definition||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||!same_type(f->arguments[0],h->parameters[0]->type))return false;
        const auto* arg=f->arguments[1];
        if(!arg||arg->kind!=TypeKind::TemplateParameter||!arg->entity||arg->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* v=static_cast<const TemplateParameterEntity*>(arg->entity);
        if(!v->non_type||v->pending||v->qualifier||v->pack||v->template_template||v->canonical!=v||
           v->expression!=predicate||v->expression_scope!=cls->templ->definition_parameters||!same_type(v->type,arg)||
           !enum_wrappers_.emplace(cls,it->second).second||!type_only_patterns_.insert(cls).second)return false;
        shape_delegates_.insert(c);
        forwarded_shapes_.insert(pred);
        ++out_.lookup_identity_checks;
        return true;
    }

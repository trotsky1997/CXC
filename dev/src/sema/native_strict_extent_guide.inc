// SPDX-License-Identifier: Apache-2.0
// A non-empty list with a same-type fold may name the dependent return
// type R<T, 1 + sizeof...(Rest)>. This is not a call or a CTAD proof.
    bool extent_guard_fold(const ConstraintPredicate* guard,const TemplateHead* h,const Scope* owner,
                           const Scope* scope,const Expr* expr) {
        if(!expr||!guard||guard->head!=h||guard->parameters!=scope||guard->owner!=owner||guard->definition!=expr||
           guard->this_type||guard->trailing||guard->type_constraint_count||guard->prototype||guard->normalized||
           guard->normalization_state!=FactState::NotStarted)return false;
        const auto* e=bare(expr);
        if(!e||e->facts||e->kind!=ExprKind::Fold)return false;
        const auto& fold=static_cast<const FoldExpr&>(*e);
        if(!fold.right||fold.op!=TokenKind::OP_LAND||fold.init||fold.invalid_empty)return false;
        const auto* use=bare(fold.pattern);
        const auto* n=use&&!use->facts?expected_id(use):nullptr;
        if(!n||n->components.size!=4||!invoke_component(n->components[2],2)||!invoke_component(n->last(),0))return false;
        const auto* ns=invoke_namespace(invoke_namespace(graph_.global,n->components[0]),n->components[1]);
        if(!ns||!element_namespace(scope,n,ns,2,2,h->ordinal))return false;
        const auto& part=n->components[2];
        const auto* entry=graph_.names.find(ns,part.identifier);
        const auto* b=entry?entry->tag:nullptr;
        if(!b||b!=entry->type||entry->value||!IsClassTemplate(b)||!b->entity||b->entity->kind!=EntityKind::Class||
           !b->ordinal||b->ordinal>=h->ordinal)return false;
        const auto* cls=static_cast<const ClassEntity*>(b->entity);
        const auto it=same_type_patterns_.find(cls);
        return invoke_tag(cls,ns,part)&&it!=same_type_patterns_.end()&&it->second.partial&&
            n->last().identifier==predicate_value_name(cls)&&
            selector_written_type_arg(part.arguments[0],h->parameters[0]->name)&&
            selector_written_type_arg(part.arguments[1],h->parameters[1]->name);
    }
    bool extent_guide_result(const DeductionGuideDecl& d,const ClassEntity* c,const Type* type,const TemplateHead* h) {
        const auto* n=transform_name(d.result);
        const auto* form=type->element->kind==TypeKind::Class?ClassOf(type->element):nullptr;
        if(!n||n->components.size!=1||n->global||n->typename_keyword||n->dependent_qualifier||
           !sequence_id(n->last(),c,2)||!record_form_identity(c,form,false))return false;
        const auto& args=n->last().arguments;
        const auto* facts=form->templ;
        const auto* p=h->parameters[0];const auto* pack=h->parameters[1];
        if(args[1].type||args[1].pack||n->last().location!=facts->specialization_location||
           facts->dependent_repeats||!same_type(facts->arguments[0],p->type)||!selector_written_type_arg(args[0],p->name))
            return false;
        const auto* sum=iterator_binary(args[1].expression,TokenKind::OP_PLUS);
        if(!sum||!iterator_literal(sum->left,"1")||!sum->right||sum->right->facts||
           sum->right->kind!=ExprKind::SizeofPack||static_cast<const SizeofPackExpr*>(sum->right)->pack!=pack->name)return false;
        const auto* arg=facts->arguments[1];
        if(!checked_type(arg)||arg->kind!=TypeKind::TemplateParameter||!arg->entity||
           arg->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* proto=static_cast<const TemplateParameterEntity*>(arg->entity)->expression_scope;
        if(!proto||proto->kind!=ScopeKind::Function||proto->parent!=p->owner||proto->directives||
           proto->entity||proto->children||!sequence_placeholder(arg,sum,proto))return false;
        const auto* b=proto->bindings;
        for(unsigned i=0;i<2;++i,b=b->next)
            if(!b||b->name||b->kind!=BindingKind::Parameter||!b->entity||b->entity->name||
               b->entity->kind!=EntityKind::Parameter||!same_type(b->type,b->entity->type)||
               !same_type(b->type,type->params[i]))return false;
        return !b&&record_formations_.emplace(form,0).second;
    }
    bool extent_guide(const TemplateDecl& t,const Scope* owner,const DeductionGuideDecl& d,const ClassEntity* c) {
        if(!extent_readers_.contains(c)||!inert_class_templates_.contains(c)||c->owner!=owner)return false;
        const auto* f=NativeStrictTemplateAudit::declared_guide(analyzer_,c);
        const auto* h=f?HeadOf(f):nullptr;
        const ConstraintPredicate* guard=nullptr;
        if(!h||!h->parameters||h->count!=2||!h->parameters[0]||h->trailing_pack!=1||h->argument_defaults||
           f->templ->deduction_guide!=DeductionGuideKind::Declared||!f->templ->trailing_result||
           !f->templated||f->member||f->defined||f->body||f->scope||f->owner!=owner||f->name!=d.name||
           f->is_explicit||f->default_arguments||f->parameters!=d.parameters||f->primary||PatternOf(f)||ArgumentsOf(f)||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->instantiated||
           f->instantiation!=FactState::NotStarted||f->used||f->definition_demanded||f->demand_node||f->demands||
           f->last_demand||f->demand_mark||!NativeStrictTemplateAudit::constraint(analyzer_,f,guard))return false;
        const auto* scope=h->parameters[0]->owner;
        const auto* type=f->type;
        if(!scope||scope->parent!=owner||!isolated_at(owner,h->ordinal)||scope->directives||
           graph_.names.find(scope,c->name)||!checked_type(type)||type->kind!=TypeKind::Function||
           type->param_count!=2||!type->params||type->variadic||type->cv||type->function_cv||
           !checked_type(type->element)||type->element->cv||!t.parameters->parameters[1]||
           !t.parameters->parameters[1]->pack||!shape_named_pack(t,h,scope,1)||
           !selector_type_head(t.parameters->parameters[0],h->parameters[0],scope,0,false,
               h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr)||
           !extent_guard_fold(guard,h,owner,scope,TemplateConstraint(t)))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* p=h->parameters[i];
            const auto* arg=d.parameters->parameters[i];
            const auto* actual=type->params[i];
            if(!arg||arg->explicit_object||arg->default_argument||arg->specifiers.size!=1||
               arg->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(arg->specifiers[0].name,p->name)||
               !checked_type(actual))return false;
            const auto* decl=arg->declarator;
            if(i) {
                if(!decl||decl->name||decl->attributes||decl->abstract||decl->nested||!decl->pointers.empty()||
                   !decl->suffixes.empty()||decl->pack!=PackPosition::BeforeName||decl->c_prototype_star||
                   decl->c_nested_type_attributes||actual->kind!=TypeKind::Expansion)return false;
                actual=actual->element;
            }else if(decl)return false;
            if(!same_type(actual,p->type))return false;
        }
        if(!extent_guide_result(d,c,type,h))return false;
        ++out_.lookup_identity_checks;
        return true;
    }

// SPDX-License-Identifier: Apache-2.0
// A collector delegates to one checked helper with a dependent sequence
// generated for precisely the extent of the first argument. Pin both
// predicates to the checked variable, class, and intrinsic definitions.
    const VariableEntity* extent_predicate(const Expr* expr,const FunctionEntity* f,unsigned count,GnuTrait kind) {
        const auto* n=expr&&!expr->facts&&!expr->adl_only?expected_id(expr):nullptr;
        const auto* b=extent_provider(n,f->template_parameters,f->definition_ordinal,count,true);
        if(!b||b->introduced_by_using||b->kind!=BindingKind::Variable||b->entity->kind!=EntityKind::Variable)
            return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!inert_shape_values_.contains(v)||!v->templ||!v->templ->initializer)return nullptr;
        const auto* id=expected_id(v->templ->initializer->expression);
        if(!id||id->components.size!=2)return nullptr;
        const auto* e=graph_.names.find(v->owner,id->components[0].identifier);
        const auto* tag=e?e->type:nullptr;
        if(!tag||!IsClassTemplate(tag)||!tag->entity||tag->entity->kind!=EntityKind::Class||
           !tag->ordinal||tag->ordinal>=b->ordinal||tag->introduced_by_using)return nullptr;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        if(!inert_shape_predicates_.contains(c)||c->owner!=v->owner||!c->templ)return nullptr;
        const auto* w=c->templ->definition;
        if(!w||w->bases.size!=1||!w->bases[0].name)return nullptr;
        const auto& args=w->bases[0].name->last().arguments;
        const auto* tr=args.size==1?args[0].expression:nullptr;
        return tr&&tr->kind==ExprKind::BuiltinTrait&&static_cast<const BuiltinTraitExpr*>(tr)->trait==kind?v:nullptr;
    }
    bool extent_condition(const FunctionEntity* f,const TemplateHead* h,bool move,
                          const Expr* expr,const ConstraintPredicate* g) {
        if(!expr||!g||g->head!=h||g->definition!=expr||g->owner!=f->owner||
           g->parameters!=f->template_parameters||g->this_type||g->trailing||g->type_constraint_count||
           g->prototype||g->normalized||g->normalization_state!=FactState::NotStarted)return false;
        const auto* both=iterator_binary(bare(expr),TokenKind::OP_LAND);
        if(!both)return false;
        const auto* left=extent_predicate(extent_negation(both->left),f,1,GnuTrait::IsArray);
        const auto* right=extent_predicate(both->right,f,2,GnuTrait::IsConstructible);
        const auto* id=h->parameters[0]->name;
        if(!left||!right||!selector_written_type_arg(expected_id(extent_negation(both->left))->last().arguments[0],id))
            return false;
        const auto& args=expected_id(both->right)->last().arguments;
        const auto* cv=extent_cv(args[0],f->template_parameters,f->definition_ordinal,id);
        const auto& a=args[1];
        return !a.pack&&!a.expression&&a.type&&a.type->specifiers.size==1&&
            a.type->specifiers[0].kind==DeclSpecKind::Name&&expected_param_name(a.type->specifiers[0].name,id)&&
            cast_reference_declarator(a.type->declarator,move?TokenKind::OP_LAND:TokenKind::OP_AMP,true,false)&&
            cv&&extent_check_use(left,h,nullptr,0)&&extent_check_use(right,h,cv,1u+move);
    }
    bool extent_count(const Expr* e,const FunctionEntity* f,const TemplateParameterEntity* width) {
        const auto* cast=extent_cast(e,0);
        const auto* n=cast?cast->type[0].name:nullptr;
        const auto* provider=sequence_.count;
        const auto* b=extent_provider(n,f->scope->children,f->definition_ordinal,1);
        if(!b||b->entity!=provider||b->kind!=BindingKind::TypeAlias||b->introduced_by_using||
           !sequence_value(n->last().arguments[0],width->name))return false;
        const auto* type=NativeStrictTemplateAudit::existing_alias(analyzer_,provider,width->type);
        const auto* form=sequence_qualified(type,sequence_.result);
        const auto* c=form&&form->kind==TypeKind::Class?ClassOf(form):nullptr;
        const auto* t=c?c->templ:nullptr;
        // The same index at the same template depth preserves the
        // original condition, with no extra pending substitution level.
        if(!t||t->pattern!=sequence_.bound||!t->dependent||t->argument_count!=3||!t->arguments||
           !same_type(t->arguments[0],sequence_.size)||!value_parameter_identity(t->arguments[1],width)||
           !checked_type(t->arguments[2])||t->arguments[2]->kind!=TypeKind::TemplateParameter||
           t->arguments[2]->entity!=sequence_.condition||!sequence_.make||
           !sequence_.make->head||sequence_.make->head->count!=2||!sequence_.make->head->parameters||
           !value_parameter_identity(t->arguments[1],sequence_.make->head->parameters[1]))return false;
        if(!sequence_.expected.contains(c)&&!sequence_form(form,sequence_.bound,0))return false;
        return sequence_consume(provider);
    }
    bool extent_collect(const FunctionEntity* f,const TemplateHead* h,const Expr* e,
                        const Identifier* id,ExtentConversion& x,const Expr* expr,const ConstraintPredicate* g) {
        if(!extent_condition(f,h,x.move,expr,g)||e->kind!=ExprKind::Call||e->facts)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* target=call.callee;
        const auto* n=target&&!target->facts&&!target->adl_only?expected_id(target):nullptr;
        if(!plain_name(n)||n->typename_keyword||n->global||n->components.size!=2||
           !element_lookup(f->scope->children,f->owner,n->components[0].identifier,n->location,f->definition_ordinal)||
           !invoke_component(n->last(),0)||call.arguments.size!=2||!iterator_id(call.arguments[0],id))return false;
        const auto* ns=invoke_namespace(f->owner,n->components[0],f->definition_ordinal);
        const auto* entry=isolated_at(ns,f->definition_ordinal)?graph_.names.find(ns,n->last().identifier):nullptr;
        const auto* b=entry&&entry->functions&&!entry->functions->next?entry->functions->binding:nullptr;
        const auto* helper=function(b);
        const auto pos=extent_conversions_.find(helper);
        if(!helper||helper->owner!=ns||b->introduced_by_using||b->declared_in!=ns||b->ordinal>=f->definition_ordinal||
           helper->definition_ordinal!=b->ordinal||pos==extent_conversions_.end()||!pos->second.helper||
           pos->second.move!=x.move||!binding_identity(b))return false;
        x.record=pos->second.record;
        return extent_count(call.arguments[1],f,h->parameters[1]);
    }

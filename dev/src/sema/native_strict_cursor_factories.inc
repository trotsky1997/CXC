// SPDX-License-Identifier: Apache-2.0
// Expect the declared deduction guide and four factories to create
// exactly one dependent result apiece. The factory cast also requests
// that same type. A selected constructor or guide is never authorized.
    bool cursor_form(const Name* name,const Type* type,const TemplateHead* h,unsigned index) {
        auto& cs=cursors_;
        const auto* primary=cs.types[index];
        if(!primary||cs.forms[index]||!checked_type(type)||type->cv||type->kind!=TypeKind::Class||
           !name||name->global||name->typename_keyword||name->components.size!=1||
           !invoke_component(name->last(),1)||name->last().identifier!=primary->name||
           !selector_written_type_arg(name->last().arguments[0],h->parameters[0]->name))return false;
        const auto* c=ClassOf(type);
        const auto* f=c?c->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->pattern!=primary||f->definition||f->definition_parameters||
           !f->dependent||f->argument_count!=1||!f->arguments||f->explicit_specialization||f->alias_stand_in||
           f->specialization_location!=name->last().location||f->definition_state!=FactState::NotStarted||
           f->explicit_instantiation||f->extern_instantiation||f->partial||f->partials||f->enclosing||
           c->scope||c->complete||c->members||c->member_count||c->layout!=FactState::NotStarted||
           c->owner!=cs.api||c->name!=primary->name||!same_type(f->arguments[0],h->parameters[0]->type)||
           analyzer_.existing_unary_class_specialization(primary,h->parameters[0]->type)!=c)return false;
        cs.forms[index]=c;
        return true;
    }
    bool cursor_guide(const TemplateDecl& t) {
        const auto& d=static_cast<const DeductionGuideDecl&>(*t.declaration);
        const auto* c=cursors_.types[Cursors::Counted];
        if(!c||c->name!=d.name||d.is_explicit||d.explicit_condition||!d.parameters||d.parameters->has_defaults||
           d.parameters->ellipsis||d.parameters->parameters.size!=2||t.parameters->parameters.size!=2)return false;
        const auto* f=NativeStrictTemplateAudit::declared_guide(analyzer_,c);
        const auto* h=f?HeadOf(f):nullptr;
        const ConstraintPredicate* constraint=nullptr;
        if(!h||!cursor_idle(f)||!sequence_head(t,h,c->owner,2,false,false,false)||h->argument_defaults||
           f->templ->deduction_guide!=DeductionGuideKind::Declared||!f->templ->trailing_result||
           !f->templated||f->member||f->defined||f->body||f->scope||f->owner!=c->owner||f->name!=d.name||
           f->is_explicit||f->parameters!=d.parameters||f->type->function_cv||f->type->param_count!=2||!f->type->params||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,constraint)||constraint)return false;
        for(unsigned i=0;i<2;++i) {
            const auto* p=h->parameters[i];
            const auto* arg=d.parameters->parameters[i];
            if(!arg||arg->explicit_object||arg->default_argument||arg->specifiers.size!=1||arg->declarator||
               !cursor_named(arg->specifiers[0],p->name)||!same_type(f->type->params[i],p->type)||
               graph_.names.find(p->owner,c->name))return false;
        }
        return cursor_form(transform_name(d.result),f->type->element,h,Cursors::Counted)&&
            cursors_.functions.insert(f).second;
    }
    bool cursor_build(CursorFrame& a,const Expr* e) {
        using X=CursorOp;
        if(!e||e->facts||e->adl_only)return false;
        const Name* n=nullptr;
        Slice<Expr*> args{};
        if(e->kind==ExprKind::FunctionalCast) {
            const auto& x=static_cast<const FunctionalCastExpr&>(*e);
            if(x.compound_type||x.type.size!=1||x.type[0].kind!=DeclSpecKind::Name||x.braced||x.aggregate)return false;
            n=x.type[0].name;
            args=x.arguments;
        }else {
            if(e->kind!=ExprKind::Call)return false;
            const auto& x=static_cast<const CallExpr&>(*e);
            if(!x.callee||x.callee->facts||x.callee->adl_only||x.callee->kind!=ExprKind::Id)return false;
            n=expected_id(x.callee);
            args=x.arguments;
        }
        return n&&!n->typename_keyword&&!n->global&&n->components.size==1&&invoke_component(n->last(),1)&&
            n->last().identifier==a.cls->name&&selector_written_type_arg(n->last().arguments[0],a.first())&&
            args.size==(a.kind==Cursors::Insert?2u:1u)&&(a.kind==Cursors::Moving?
                cursor_tree(a,args[0],{X::Xvalue,X::First}):iterator_id(args[0],a.arg))&&
            (args.size==1||iterator_id(args[1],a.second));
    }
    bool cursor_factory(const TemplateDecl& t,const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h,
                        const DeclaratorSuffix& fn) {
        using K=TokenKind;using T=CursorType;
        const auto* result=ClassOf(f->type->element);
        const auto* primary=result&&result->templ?result->templ->pattern:nullptr;
        if(!primary)return false;
        unsigned i=Cursors::Moving;
        while(i<=Cursors::Insert&&cursors_.types[i]!=primary)++i;
        if(i>Cursors::Insert||i==Cursors::Counted||i==Cursors::Reverse||
           !sequence_head(t,h,cursors_.api,1,false,false,false)||graph_.names.find(f->template_parameters,primary->name))
            return false;
        CursorFrame a{static_cast<Cursors::Family>(i),primary,h,f->scope};
        a.point=h->ordinal;
        const bool ce=i!=Cursors::Front;
        const bool move=i==Cursors::Moving;
        const bool insert=i==Cursors::Insert;
        const auto& q=fn.qualifiers;
        if(f->is_constexpr!=ce||d.specifiers.size!=1+unsigned(ce)||(ce&&!cursor_keyword(d.specifiers[0],K::KW_CONSTEXPR))||
           d.specifiers[ce].kind!=DeclSpecKind::Name||!cursor_ptr(d.declarator,K::KW_VOID)||
           !cursor_arguments(a,f,move?T::Unit:T::Owner,insert?T::Position:T::None)||
           q.size!=unsigned(!insert)||f->nothrow!=(i==Cursors::Front||i==Cursors::Back)||f->noexcept_pending!=move||
           (!insert&&(q[0].kind!=FunctionQualifierKind::Noexcept||q[0].has_operand!=move)))return false;
        if(move) {
            const auto* spec=expected_noexcept(q[0].noexcept_operand);
            if(!spec||spec->facts||!cursor_build(a,spec->operand)||
               !NativeStrictTemplateAudit::pending_exception(analyzer_,f,q[0].noexcept_operand))return false;
        }
        return cursor_build(a,cursor_return(d.body.body->items[0]))&&
            cursor_form(d.specifiers[ce].name,f->type->element,h,i);
    }
    bool cursor_free(const TemplateDecl& t) {
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        const auto* h=f?HeadOf(f):nullptr;
        if(!h||!cursor_idle(f)||f->owner!=cursors_.api||!f->templated||f->member||f->is_operator||
           f->is_explicit||f->internal_linkage||f->type->function_cv||!f->defined||(!f->inline_member&&f->is_constexpr)||
           !f->definition_ordinal||f->definition_ordinal!=d.declared->ordinal||d.declared->hidden||d.declared->invisible||
           d.declared->introduced_by_using||f->constraint_predicate||!binding_identity(d.declared)||
           !isolated_at(f->owner,f->definition_ordinal)||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           f->definition_location!=d.location+1||d.attributes||!d.declarator||d.declarator->abstract||
           d.declarator->suffixes.size!=1||!expected_param_name(d.declarator->name,f->name)||
           !f->scope||f->scope->parent!=f->template_parameters||!f->scope->children||
           f->scope->children->directives||f->scope->children->children||f->scope->children->bindings||
           f->scope->children->next_sibling||!f->template_parameters||f->template_parameters->parent!=f->owner||
           f->body!=&d.body||d.body.try_block||d.body.ctor_initializer||d.body.reserved_call||
           !d.body.body||d.body.body->items.size!=1||!f->parameters||!checked_type(f->type->element))return false;
        const auto& suffix=d.declarator->suffixes[0];
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||
           f->parameters->ellipsis||f->parameters->has_defaults)return false;
        if(f->type->element->kind==TypeKind::Class) {
            if(!cursor_factory(t,d,f,h,suffix))return false;
        }else if(!cursor_endpoint(t,d,f,h,suffix))return false;
        return cursors_.functions.insert(f).second;
    }

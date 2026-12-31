// Exact inline constexpr bool forwarding variable; only real Bool value reads.
    struct TrivialCopyForward {const ClassEntity* predicate;const Identifier* member;};
    std::unordered_map<const VariableEntity*,TrivialCopyForward> trivial_copy_forwards_;
    const Identifier* trivial_copy_value_member(const ClassEntity* primary) {
        const auto* f=primary?primary->templ:nullptr;const auto* w=f?f->definition:nullptr;
        if(!w||w->members.size!=5||!w->members[0]||w->members[0]->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*w->members[0]);
        if(d.declarators.size!=1)return nullptr;
        const auto* b=d.declarators[0].declared;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        return v&&v->owner==primary->scope&&b->declared_in==primary->scope&&v->is_static&&v->is_constexpr?v->name:nullptr;
    }
    static bool const_bool(const Type* t) {
        return t&&t->kind==TypeKind::Fundamental&&t->fundamental==FundamentalType::Bool&&t->cv==kConst;
    }
#include "sema/native_strict_borrow_predicate.inc"
    bool type_only_trivial_copy_forward(const TemplateDecl& t,const Scope* shape_owner=nullptr) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||(!shape_owner&&list->parameters.size!=1)||TemplateConstraint(t)||!d||d->kind!=DeclKind::Simple)return false;
        const auto* wp=list->parameters[0];
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(!wp||!step(t.location)||decl.attributes||decl.decomposition||decl.declarators.size!=1||decl.specifiers.size!=3)return false;
        const TokenKind expected[]={TokenKind::KW_INLINE,TokenKind::KW_CONSTEXPR,TokenKind::KW_BOOL};
        for(uint32_t i=0;i<3;++i)if(decl.specifiers[i].kind!=DeclSpecKind::Keyword||decl.specifiers[i].keyword!=expected[i])return false;
        const auto& entry=decl.declarators[0];const auto* w=entry.declarator;const auto* init=entry.initializer;
        if(!w||w->abstract||w->nested||!w->pointers.empty()||!w->suffixes.empty()||w->attributes||
           w->pack!=PackPosition::None||w->c_prototype_star||w->c_nested_type_attributes||!plain_name(w->name)||
           w->name->global||w->name->components.size!=1||!init||init->kind!=InitializerKind::Assign||
           !init->arguments.empty()||!init->expression)return false;
        const bool borrow=shape_owner&&list->parameters.size==2&&init->expression->kind==ExprKind::Binary;
        if(!borrow&&init->expression->kind!=ExprKind::Id)return false;
        const auto* b=entry.declared;
        const auto* v=b&&b->kind==BindingKind::Variable&&b->entity&&b->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(b->entity):nullptr;
        const auto* f=v?v->templ:nullptr;const auto* h=f?f->head:nullptr;
        if(!v||!f||!h||!v->owner||v->owner->kind!=ScopeKind::Namespace||b->declared_in!=v->owner||
           v->name!=w->name->last().identifier||b->name!=v->name||!const_bool(v->type)||!same_type(v->type,b->type)||
           !checked_type(v->type)||!v->is_constexpr||v->is_static||v->is_extern||v->member||v->is_thread_local||
           v->is_mutable||v->is_constinit||v->alignment_request||v->c_linkage||f->pattern||f->arguments||f->argument_count||
           f->partials||f->partial_positions||f->explicit_definition||f->demanded||f->auto_type||f->initializer!=init||
           !f->parameters||f->parameters->parent!=v->owner||f->scope!=f->parameters||
           !shape_pattern_head(t,h,f->parameters,shape_owner,v->owner))return false;
        const auto* ve=graph_.names.find(v->owner,v->name);if(!ve||ve->value!=b)return false;
        if(borrow)return borrow_predicate(v,b,h,init->expression);
        const auto* n=static_cast<const IdExpr*>(init->expression)->name;
        if(!n||n->global||n->typename_keyword||n->components.size!=2)return false;
        const auto& first=n->components[0];const auto& last=n->components[1];
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||first.arguments.size!=h->count||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments)return false;
        for(uint32_t i=0;i<h->count;++i)
            if(!shape_forward_arg(first.arguments[i],h->parameters[i]))return false;
        const auto* pe=graph_.names.find(v->owner,first.identifier);const auto* tag=pe?pe->tag:nullptr;
        const auto* pred=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        if(shape_owner) {
            if(pe&&pe->type&&pe->type->introduced_by_using)
                return imported_shape_value(v,h,pe->type,last.identifier);
            const auto shape=inert_shape_predicates_.find(pred);
            if(shape==inert_shape_predicates_.end()||pred->owner!=v->owner||tag->declared_in!=v->owner||
               pred->name!=first.identifier||pred->templ->head->count!=h->count||
               pred->templ->head->trailing_pack!=h->trailing_pack||
               last.identifier!=trivial_copy_value_member(shape->second)||
               !inert_shape_values_.insert(v).second)return false;
            forwarded_shapes_.insert(pred);
            ++out_.lookup_identity_checks;
            return true;
        }
        const auto it=trivial_copy_patterns_.find(pred);
        if(it==trivial_copy_patterns_.end()||pred->owner!=v->owner||tag->declared_in!=v->owner||pred->name!=first.identifier||
           last.identifier!=trivial_copy_value_member(it->second.bool_primary))return false;
        if(!trivial_copy_forwards_.emplace(v,TrivialCopyForward{pred,last.identifier}).second)return false;
        ++out_.trivial_copy_forward_pattern_checks;return true;
    }
    bool checked_forward_bool_read(const Expr* e,const VariableEntity* v) {
        const auto* f=e?e->facts:nullptr;const auto* c=f?f->conversion:nullptr;
        return f&&v&&e->kind==ExprKind::Id&&f->entity==v&&f->category==ValueCategory::LValue&&
            (f->flags&kStaticConstant)&&!(f->flags&(kOperatorCall|kUserConverted))&&f->value<=1&&
            const_bool(f->type)&&same_type(f->type,v->type)&&c&&c->form==ConversionForm::Standard&&
            c->first==LvalueTransform::LvalueToRvalue&&c->second==ValueConversion::None&&!c->constructor&&
            !c->argument&&!c->after&&c->result&&same_type(c->result->unqualified,v->type->unqualified);
    }
    bool type_only_trivial_copy_forward_value(const Expr* e) {
        const auto* entity=named(e);const auto* v=entity&&entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(entity):nullptr;
        const auto* f=v?v->templ:nullptr;
        if(!f||!f->pattern||f->argument_count!=1||!f->arguments||f->head||f->explicit_definition||f->demanded||
           f->state!=FactState::Done||!f->initializer||f->initializer->kind!=InitializerKind::Assign||
           !f->binding||!f->binding->hidden||f->binding->entity!=v||f->binding->kind!=BindingKind::Variable||
           f->binding->declared_in!=v->owner||!same_type(f->binding->type,v->type)||!v->defined||!v->is_constexpr||
           v->is_static||v->is_extern||v->member||v->is_thread_local||!const_bool(v->type)||v->constant!=ConstantState::Value||
           !same_type(v->value.type,v->type->unqualified)||v->value.bits>1||!checked_forward_bool_read(e,v)||e->facts->value!=v->value.bits)return false;
        const auto it=trivial_copy_forwards_.find(f->pattern);
        const auto* pf=f->pattern->templ;
        if(it==trivial_copy_forwards_.end()||!pf||pf->partials||pf->partial_positions||!pf->initializer||
           v->owner!=f->pattern->owner||v->name!=f->pattern->name||!same_type(v->type,f->pattern->type)||
           f->initializer==pf->initializer||f->initializer->location!=pf->initializer->location||!f->scope||
           !f->initializer->expression||f->initializer->expression==pf->initializer->expression||
           !trivial_copy_operand(f->arguments[0]))return false;
        const auto* pred=analyzer_.existing_unary_class_specialization(it->second.predicate,f->arguments[0]);
        const ClassEntity* base=nullptr;bool result=false;
        if(!pred||!pred->templ||pred->templ->pattern!=it->second.predicate||!checked_trivial_copy_instance(pred,base,result)||
           !same_type(pred->templ->arguments[0],f->arguments[0])||!base||v->value.bits!=uint64_t(result))return false;
        const auto* me=graph_.names.find(base->scope,it->second.member);const auto* mb=me?me->value:nullptr;
        const auto* member=mb&&mb->entity&&mb->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(mb->entity):nullptr;
        const auto* init=f->initializer->expression;
        if(!member||!member->templ||member->templ->demanded||member->templ->explicit_definition||
           init->location!=pf->initializer->expression->location||!checked_forward_bool_read(init,member)||
           init->facts->value!=uint64_t(result))return false;
        ++out_.trivial_copy_forward_value_checks;++out_.trivial_copy_forward_fold_checks;
        ++out_.trivial_copy_forward_member_checks;++out_.lookup_identity_checks;return true;
    }

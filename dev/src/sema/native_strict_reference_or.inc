// Exact dependent type-only is_reference OR of two independently checked
// unary predicate members on the same canonical argument.
    struct ReferenceOrPattern {
        const ClassEntity* left;
        const ClassEntity* right;
        const ClassEntity* bool_primary;
    };
    std::unordered_map<const ClassEntity*,ReferenceOrPattern> reference_or_patterns_;
    const Identifier* predicate_value_name(const ClassEntity* primary) {
        const auto* base=same_type_base(primary,false);
        const auto* p=base?base->templ->pattern:nullptr;
        const auto* f=p?p->templ:nullptr;const auto* w=f?f->definition:nullptr;
        if(!w||w->members.size!=5||!w->members[0]||w->members[0]->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*w->members[0]);
        if(d.declarators.size!=1)return nullptr;
        const auto* b=d.declarators[0].declared;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        return v&&v->owner==p->scope&&b->declared_in==p->scope&&v->is_static&&v->is_constexpr?v->name:nullptr;
    }
    const ClassEntity* reference_or_operand(const Expr* e,const Scope* scope,const Identifier* param,
                                            UnaryPredicateKind kind) {
        if(!e||e->kind!=ExprKind::Id)return nullptr;
        const auto* n=static_cast<const IdExpr*>(e)->name;
        if(!n||n->global||n->typename_keyword||n->components.size!=2)return nullptr;
        const auto& first=n->components[0];const auto& last=n->components[1];
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||
           first.arguments.size!=1||last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments||
           !selector_written_type_arg(first.arguments[0],param))return nullptr;
        const auto* entry=graph_.names.find(scope,first.identifier);const auto* tag=entry?entry->tag:nullptr;
        const auto* cls=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        if(!cls||tag->declared_in!=scope||cls->owner!=scope||cls->name!=first.identifier)return nullptr;
        const auto it=unary_predicates_.find(cls);
        if(it==unary_predicates_.end()||it->second.kind!=kind||!it->second.partial||
           last.identifier!=predicate_value_name(cls))return nullptr;
        // A dependent operand may not yet have expression facts. If the
        // analyzer published a nondependent value, it is not this proof.
        if(e->facts&&e->facts->type&&e->facts->type->dependence!=2&&
           (e->facts->type->kind!=TypeKind::Fundamental||e->facts->type->fundamental!=FundamentalType::Bool))return nullptr;
        return cls;
    }
    bool type_only_reference_or(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class||list->parameters.size!=1)return false;
        const auto* wp=list->parameters[0];
        if(!wp||wp->kind!=TemplateParameterKind::Type||!step(t.location))return false;
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* w=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||!w->has_base_clause||w->bases.size!=1||
           w->attributes||w->pack||!w->members.empty()||!plain_name(w->name)||w->name->global||w->name->components.size!=1)return false;
        const auto& wb=w->bases[0];const auto* n=wb.name;
        if(wb.is_virtual||wb.virtual_first||wb.pack||!wb.dependent||(wb.has_access&&wb.access!=TokenKind::KW_PUBLIC)||
           !n||n->global||n->dependent_qualifier||n->components.size!=1||n->last().kind!=NameComponentKind::Identifier||
           n->last().template_keyword||!n->last().has_arguments||n->last().arguments.size!=1)return false;
        const auto& arg=n->last().arguments[0];
        const auto* e=arg.expression;
        if(arg.type||arg.pack||!e||e->kind!=ExprKind::Binary)return false;
        const auto& op=static_cast<const BinaryExpr&>(*e);
        if(op.op!=TokenKind::OP_LOR||op.alternative||!step(e->location))return false;
        const auto* cls=selector_definition(w,t.location);const auto* f=cls?cls->templ:nullptr;const auto* h=f?f->head:nullptr;
        // The actual analyzer retains the deferred dependent base type,
        // but deliberately has no materialized BaseClass node on the pattern.
        if(!cls||!f||!h||f->definition!=w||f->role!=TemplateRole::Template||f->partials||f->partial_positions||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||!cls->scope||cls->scope->entity!=cls||
           !f->definition_parameters||cls->scope->parent!=f->definition_parameters||
           cls->name!=w->name->last().identifier||!cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||
           !checked_type(cls->type)||!cls->complete||!cls->empty||cls->anonymous||cls->dynamic||cls->polymorphic||
           cls->members||cls->member_count||cls->bases||cls->base_count||!cls->dependent_bases||
           cls->user_declared_constructor||cls->inherits_constructors||cls->members_initialized||
           cls->pack||cls->packed||cls->may_alias||cls->alignment_request||
           h->count!=1||h->trailing_pack!=1||!h->parameters||
           !selector_type_head(wp,h->parameters[0],f->definition_parameters,0,false,
              h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr))return false;
        const auto* ce=graph_.names.find(cls->owner,cls->name);
        if(!ce||!ce->tag||!IsClassTemplate(ce->tag)||ce->tag->entity!=cls||ce->tag->declared_in!=cls->owner)return false;
        const auto* be=graph_.names.find(cls->owner,n->last().identifier);const auto* bb=be?be->type:nullptr;
        const auto aliased=checked_boolean_aliases_.find(bb);
        if(!bb||bb->declared_in!=cls->owner||!bb->entity||bb->entity->owner!=cls->owner||
           aliased==checked_boolean_aliases_.end())return false;
        const auto* left=reference_or_operand(op.left,cls->owner,wp->name,UnaryPredicateKind::Lvalue);
        const auto* right=reference_or_operand(op.right,cls->owner,wp->name,UnaryPredicateKind::Rvalue);
        if(!left||!right||left==right)return false;
        // Actual observed dependent type selected by ordinary semantic base
        // lookup before deferring its layout. No reconstruction/forcing.
        const auto* ty=graph_.logical_or_base_type(&wb);
        const auto* base=ty&&ty->kind==TypeKind::Class&&!ty->cv&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        const auto* bf=base?base->templ:nullptr;
        if(!bf||bf->role!=TemplateRole::Specialization||!bf->dependent||bf->partial||bf->explicit_specialization||
           bf->explicit_instantiation||bf->extern_instantiation||bf->alias_stand_in||bf->pattern!=aliased->second||
           bf->argument_count!=2||!bf->arguments||!same_type(ty,base->type))return false;
        const auto* bt=bf->arguments[0];const auto* v=bf->arguments[1];
        if(!bt||bt->kind!=TypeKind::Fundamental||bt->fundamental!=FundamentalType::Bool||bt->cv||!checked_type(bt)||
           !v||v->kind!=TypeKind::TemplateParameter||!v->entity||v->entity->kind!=EntityKind::TemplateParameter||!checked_type(v))return false;
        // The actual dependent argument is not TypeKind::Value yet:
        // Analyzer::matched_element checks value kind but only converts
        // a concrete Value. The OR expression's canonical placeholder may
        // therefore have no value_type before substitution. Reconcile the
        // real selected alias's named bool parameter and actual underlying
        // integral_constant<bool,V> identity; do not invent its type.
        const auto* alias=bb->kind==BindingKind::TypeAlias&&!bb->aligned_alias&&bb->entity->kind==EntityKind::AliasTemplate?
            static_cast<const AliasTemplateEntity*>(bb->entity):nullptr;
        const auto* ah=alias?alias->head:nullptr;
        if(!ah||ah->count!=1||ah->trailing_pack!=1||!ah->parameters||alias->discarded||
           (ah->defaults&&ah->defaults[0])||(ah->default_values&&ah->default_values[0])||
           !same_type(bb->type,alias->type))return false;
        const auto* ap=ah->parameters[0];
        if(!ap||!ap->name||!ap->non_type||ap->pack||ap->template_template||ap->index||
           !ap->owner||ap->owner->kind!=ScopeKind::TemplateParameters||ap->owner->parent!=cls->owner||
           !same_type(ap->value_type,bt))return false;
        const auto* pe=graph_.names.find(ap->owner,ap->name);const auto* pb=pe?pe->value:nullptr;
        if(!pb||pb->kind!=BindingKind::TemplateValue||pb->entity!=ap||pb->declared_in!=ap->owner||
           !same_type(pb->type,bt))return false;
        const auto* at=alias->type;
        const auto* ac=at&&at->kind==TypeKind::Class&&at->entity&&at->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(at->entity):nullptr;
        const auto* af=ac?ac->templ:nullptr;
        if(!af||af->role!=TemplateRole::Specialization||af->partial||af->pattern!=aliased->second||
           af->argument_count!=2||!af->arguments||!same_type(af->arguments[0],bt)||
           !value_parameter_identity(af->arguments[1],ap))return false;
        const auto* ph=static_cast<const TemplateParameterEntity*>(v->entity);
        if(!ph->non_type||ph->pack||ph->template_template||ph->qualifier||!ph->canonical||
           ph->expression!=e||ph->expression_scope!=f->definition_parameters||
           !same_type(v,ph->type)||ph->canonical->expression!=e||ph->canonical->expression_scope!=f->definition_parameters||
           !ph->canonical->non_type||ph->canonical->pack||ph->canonical->template_template||
           !same_type(v,ph->canonical->type))return false;
        const bool actual_untyped=!ph->value_type&&!ph->canonical->value_type;
        if(!actual_untyped&&(!same_type(ph->value_type,bt)||!same_type(ph->canonical->value_type,bt)))return false;
        if(!reference_or_patterns_.emplace(cls,ReferenceOrPattern{left,right,aliased->second}).second||
           !type_only_patterns_.insert(cls).second)return false;
        ++out_.reference_or_pattern_checks;return true;
    }
    bool reference_or_concrete_operand(const ClassEntity* primary,const Type* arg,bool expected) {
        // Existing canonical cache lookup only. No demand to instantiate a
        // skipped operand, no synthesized record, no cache request counter.
        const auto* cls=analyzer_.existing_unary_class_specialization(primary,arg);
        const auto* f=cls?cls->templ:nullptr;
        const auto it=unary_predicates_.find(primary);
        if(it==unary_predicates_.end()||!it->second.partial||!f||f->role!=TemplateRole::Specialization||f->dependent||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           f->pattern!=primary||f->argument_count!=1||!f->arguments||!same_type(f->arguments[0],arg)||
           (expected?f->partial!=it->second.partial:f->partial!=nullptr)||
           !cls->complete||!cls->empty||cls->members||cls->member_count||cls->dynamic||cls->polymorphic)return false;
        return checked_inherited_predicate_value(cls,same_type_base(cls,expected),expected);
    }
    bool type_only_reference_or_concrete_alias(const Binding* binding) {
        const auto* ty=binding?binding->type:nullptr;
        const auto* cls=ty&&ty->kind==TypeKind::Class&&!ty->cv&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           f->argument_count!=1||!f->arguments||!binding->declared_in||binding->declared_in->kind!=ScopeKind::Namespace||
           !binding->entity||binding->entity->owner!=binding->declared_in||!same_type(ty,cls->type)||
           !cls->complete||!cls->empty||cls->members||cls->member_count||cls->dynamic||cls->polymorphic)return false;
        const auto it=reference_or_patterns_.find(f->pattern);
        if(it==reference_or_patterns_.end()||!cv_query_operand(f->arguments[0]))return false;
        const auto* arg=f->arguments[0];const auto* canon=arg->canonical;
        const bool l=canon->kind==TypeKind::LValueReference,r=canon->kind==TypeKind::RValueReference;
        // Deliberately evaluate and verify BOTH existing operand identities,
        // independent of the language's short circuit when left is true.
        const bool left=reference_or_concrete_operand(it->second.left,arg,l);
        const bool right=reference_or_concrete_operand(it->second.right,arg,r);
        if(!left||!right)return false;
        const bool result=l||r;
        const auto* base=same_type_base(cls,result,true);
        if(!base||base->templ->pattern!=it->second.bool_primary||
           !checked_inherited_predicate_value(cls,base,result))return false;
        ++out_.reference_or_concrete_checks;out_.reference_or_operand_checks+=2;++out_.reference_or_value_checks;
        return true;
    }

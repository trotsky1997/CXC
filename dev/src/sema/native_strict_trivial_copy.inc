// Exact declaration-only trivial copy predicate. Real analyzer fold evidence,
// not a copy/lifetime rule or a guess from record size.
    struct TrivialCopyPattern {const Expr* expression;const ClassEntity* bool_primary;};
    std::unordered_map<const ClassEntity*,TrivialCopyPattern> trivial_copy_patterns_;
    bool type_only_trivial_copy(const TemplateDecl& t,const Scope* shape_owner=nullptr) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class||(!shape_owner&&list->parameters.size!=1))return false;
        const auto* wp=list->parameters[0];
        if(!wp||wp->kind!=TemplateParameterKind::Type||!step(t.location))return false;
        const auto& declaration=static_cast<const ClassDecl&>(*d);
        const auto* w=declaration.specifier.kind==DeclSpecKind::Class?declaration.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||!w->has_base_clause||w->bases.size!=1||
           w->attributes||w->pack||!w->members.empty()||!plain_name(w->name)||w->name->global||w->name->components.size!=1)return false;
        const auto& wb=w->bases[0];const auto* n=wb.name;
        if(wb.is_virtual||wb.virtual_first||wb.pack||!wb.dependent||(wb.has_access&&wb.access!=TokenKind::KW_PUBLIC)||
           !n||n->global||n->dependent_qualifier||
           (n->components.size!=1&&(!shape_owner||n->components.size!=2))||n->last().kind!=NameComponentKind::Identifier||
           n->last().template_keyword||!n->last().has_arguments||n->last().arguments.empty()||
           (n->last().arguments.size!=1&&(!shape_owner||n->last().arguments.size!=2)))return false;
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
           !shape_pattern_head(t,h,f->definition_parameters,shape_owner,cls->owner))return false;
        const auto* ce=graph_.names.find(cls->owner,cls->name);
        if(!ce||!ce->tag||!IsClassTemplate(ce->tag)||ce->tag->entity!=cls||ce->tag->declared_in!=cls->owner)return false;
        if(n->components.size==2)return enum_wrapper(cls,wb);
        if(shape_owner&&(n->last().arguments.size!=1||n->last().arguments[0].type))
            return shape_delegate(cls,wb,n->last());
        const auto& arg=n->last().arguments[0];
        const auto* e=arg.expression;
        if(arg.type||arg.pack||!e||e->kind!=ExprKind::BuiltinTrait)return false;
        const auto& trait=static_cast<const BuiltinTraitExpr&>(*e);
        if(trait.operand||!step(e->location))return false;
        if(shape_owner) {
            if(!shape_operand_identity(t,trait))return false;
        }else {
            if(trait.trait!=GnuTrait::IsTriviallyCopyable||trait.types.size!=1)return false;
            const auto* tn=transform_name(trait.types[0]);
            if(!plain_name(tn)||tn->global||tn->components.size!=1||tn->last().identifier!=wp->name)return false;
        }
        const auto* be=graph_.names.find(cls->owner,n->last().identifier);
        const auto* bb=be?be->type:nullptr;
        if(!bb||bb->declared_in!=cls->owner||!bb->entity)return false;
        if(shape_owner&&bb->introduced_by_using) {
            bb=shape_import(bb);
            if(!bb)return false;
        }else if(bb->entity->owner!=cls->owner)return false;
        const auto aliased=checked_boolean_aliases_.find(bb);
        if(aliased==checked_boolean_aliases_.end())return false;
        // Actual observed dependent type selected by ordinary semantic base
        // lookup before deferring its layout. No reconstruction/forcing.
        const auto* observed=shape_owner?nullptr:graph_.trivial_copy_observations.find_base(cls);
        if(!shape_owner&&(!observed||observed->expression!=e))return false;
        const auto* ty=shape_owner?graph_.logical_or_bases.find(&wb):observed->type;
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
        // a concrete Value. The builtin expression's canonical placeholder may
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
           !ap->owner||ap->owner->kind!=ScopeKind::TemplateParameters||ap->owner->parent!=bb->declared_in||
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
        if(shape_owner) {
            if(!inert_shape_predicates_.emplace(cls,aliased->second).second||
               !type_only_patterns_.insert(cls).second)return false;
            ++out_.lookup_identity_checks;
            return true;
        }
        if(!trivial_copy_patterns_.emplace(cls,TrivialCopyPattern{e,aliased->second}).second||
           !type_only_patterns_.insert(cls).second)return false;
        ++out_.trivial_copy_pattern_checks;return true;
    }
    bool trivial_copy_operand(const Type* t) {
        if(!t||t->dependence==2||!checked_type(t))return false;
        if(reference(t))t=t->element;
        if(!t||!t->unqualified||t->dependence==2||!checked_type(t))return false;
        const auto* unq=t->unqualified;
        if(scalar(unq,true)||byte_type(unq)||wide_unsigned(unq))return true;
        const auto* cls=unq->kind==TypeKind::Class&&unq->entity&&unq->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(unq->entity):nullptr;
        return cls&&class_shapes_.contains(cls)&&cls->key!=TokenKind::KW_UNION&&cls->complete&&same_type(unq,cls->type);
    }
    bool checked_trivial_copy_instance(const ClassEntity* cls,const ClassEntity*& base,bool& result) {
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->argument_count!=1||!f->arguments||
           !cls->complete||!cls->empty||cls->members||cls->member_count||cls->dynamic||cls->polymorphic)return false;
        const auto it=trivial_copy_patterns_.find(f->pattern);
        if(it==trivial_copy_patterns_.end()||!trivial_copy_operand(f->arguments[0]))return false;
        const auto* arg=f->arguments[0];
        // Actual concrete copied trait expression from this exact class's selected base.
        const auto* observed=graph_.trivial_copy_observations.find_base(cls);
        const auto* e=observed?observed->expression:nullptr;
        if(!e||e==it->second.expression||e->location!=it->second.expression->location||e->kind!=ExprKind::BuiltinTrait)return false;
        const auto& trait=static_cast<const BuiltinTraitExpr&>(*e);
        if(trait.trait!=GnuTrait::IsTriviallyCopyable||trait.types.size!=1||trait.operand)return false;
        const auto* folded=graph_.trivial_copy_observations.find_fold(e);
        if(!folded||!same_type(folded->operand,arg)||!folded->result||folded->result->kind!=TypeKind::Fundamental||
           folded->result->fundamental!=FundamentalType::Bool||folded->result->cv||folded->bits>1||!checked_type(folded->result))return false;
        result=folded->bits!=0;
        if((reference(arg)||IsVoid(arg))&&result)return false;
        base=same_type_base(cls,result,true);
        if(!base||base->templ->pattern!=it->second.bool_primary||!same_type(base->type,observed->type)||
           !checked_inherited_predicate_value(cls,base,result))return false;
        return true;
    }

    bool type_only_trivial_copy_concrete_alias(const Binding* binding) {
        const auto* ty=binding?binding->type:nullptr;
        const auto* cls=ty&&ty->kind==TypeKind::Class&&!ty->cv&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        if(!cls||!binding->declared_in||binding->declared_in->kind!=ScopeKind::Namespace||!binding->entity||
           binding->entity->owner!=binding->declared_in||!same_type(ty,cls->type))return false;
        const ClassEntity* base=nullptr;bool result=false;
        if(!checked_trivial_copy_instance(cls,base,result))return false;
        ++out_.trivial_copy_concrete_checks;++out_.trivial_copy_fold_checks;++out_.trivial_copy_value_checks;return true;
    }

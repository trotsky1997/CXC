// SPDX-License-Identifier: Apache-2.0
// Keep builtin transform patterns out of ordinary remove-cv/ref composition.
// A read of a class predicate introduced by using must identify the original
// checked entity and its actual inherited static constexpr bool, not a name.
    std::unordered_map<const ClassEntity*,const Binding*> builtin_transforms_;
    bool has_shape_declarations() const {
        return !fixed_storages_.empty()||!inert_shape_predicates_.empty()||!inert_shape_values_.empty()||!builtin_transforms_.empty()||
            !enum_selectors_.empty()||!common_heads_.empty()||!common_selectors_.empty()||!integer_maps_.empty()||
            !invoke_selectors_.empty();
    }
    bool shape_primary(const ClassEntity* primary) const {
        return fixed_storages_.contains(primary)||extent_projections_.contains(primary)||
            inert_shape_predicates_.contains(primary)||builtin_transforms_.contains(primary)||
            enum_selectors_.contains(primary)||enum_wrappers_.contains(primary)||
            common_heads_.contains(primary)||common_selectors_.contains(primary)||
            integer_maps_.contains(primary)||integer_wrappers_.contains(primary)||
            invoke_selectors_.contains(primary)||invoke_results_.contains(primary);
    }
    bool builtin_transform(const TemplateDecl& t,const ClassEntity* cls,const AliasDecl& a,
                           const TemplateParameterEntity* p) {
        const auto* f=cls->templ;
        const auto* e=a.type->specifiers[0].operand;
        if(!e||e->kind!=ExprKind::BuiltinTrait||f->partials||f->partial_positions||
           !shape_pattern_head(t,f->head,f->definition_parameters,cls->owner,cls->owner))return false;
        const auto kind=static_cast<const BuiltinTraitExpr*>(e)->trait;
        if(kind!=GnuTrait::AddLvalueReference&&kind!=GnuTrait::AddRvalueReference&&kind!=GnuTrait::AddPointer&&
           kind!=GnuTrait::Decay&&kind!=GnuTrait::RemoveExtent)return false;
        if(graph_.names.find(cls->scope,p->name)||!shape_transform_type(a.type,a.declared->type,p,kind,false,cls->scope)||
           !builtin_transforms_.emplace(cls,a.declared).second||!type_only_patterns_.insert(cls).second)return false;
        ++out_.type_only_template_checks;
        ++out_.type_only_template_alias_checks;
        return true;
    }
    const Identifier* imported_shape_member(const ClassEntity* cls) {
        const auto same=same_type_patterns_.find(cls);
        if(same!=same_type_patterns_.end()&&same->second.partial)return predicate_value_name(cls);
        const auto unary=unary_predicates_.find(cls);
        if(unary!=unary_predicates_.end()&&unary->second.partial)return predicate_value_name(cls);
        const auto ref=reference_or_patterns_.find(cls);
        if(ref!=reference_or_patterns_.end())return trivial_copy_value_member(ref->second.bool_primary);
        const auto ptr=pointer_delegates_.find(cls);
        if(ptr!=pointer_delegates_.end())return predicate_value_name(ptr->second.impl);
        return nullptr;
    }
    bool imported_shape_value(const VariableEntity* v,const TemplateHead* h,const Binding* b,const Identifier* member) {
        if(b->declared_in!=v->owner||b->hidden||b->invisible||!b->name||!IsClassTemplate(b)||!b->entity||
           b->entity->kind!=EntityKind::Class||!b->entity->owner||b->entity->owner->kind!=ScopeKind::Namespace)return false;
        const auto* cls=static_cast<const ClassEntity*>(b->entity);
        const auto* entry=graph_.names.find(cls->owner,b->name);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||tag->introduced_by_using||tag->entity!=cls||tag->declared_in!=cls->owner||
           cls->name!=b->name||!same_type(tag->type,b->type)||!member||member!=imported_shape_member(cls)||
           !cls->templ||!cls->templ->head||cls->templ->head->count!=h->count||
           cls->templ->head->trailing_pack!=h->trailing_pack||!inert_shape_values_.insert(v).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }

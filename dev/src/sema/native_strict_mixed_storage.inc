// Exact production mixed storage's immutable local active alternative.
// No generic class template, union copy/transition, nested pointer or ABI.
    std::unordered_set<const ClassEntity*> mixed_union_patterns_;
    struct MixedUnionShape {
        const DataMember* value;const DataMember* error;
        const DataMember* kind;const DataMember* index;
    };
    std::unordered_map<const ClassEntity*,MixedUnionShape> mixed_union_shapes_;
    const ClassEntity* match_mixed_union_pattern(const TemplateDecl& t) {
        const auto* list=t.parameters;const auto* d=t.declaration;
        if(!list||list->parameters.size!=2||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class)return nullptr;
        const auto& decl=static_cast<const ClassDecl&>(*d);
        const auto* w=decl.specifier.kind==DeclSpecKind::Class?decl.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_UNION||w->final||w->has_base_clause||!w->bases.empty()||w->attributes||w->pack||
           !plain_name(w->name)||w->name->global||w->name->components.size!=1||w->members.size!=2||!step(t.location))return nullptr;
        const ClassEntity* cls=nullptr;const DataMember* fields[2]={};
        for(uint32_t i=0;i<2;++i) {
            const auto* wp=list->parameters[i];const auto* item=w->members[i];
            if(!wp||!item||item->kind!=DeclKind::Simple||!step(item->location))return nullptr;
            const auto& field=static_cast<const SimpleDecl&>(*item);
            if(field.attributes||field.decomposition||field.declarators.size!=1||field.specifiers.size!=1||
               field.specifiers[0].kind!=DeclSpecKind::Name||!plain_name(field.specifiers[0].name)||
               field.specifiers[0].name->global||field.specifiers[0].name->components.size!=1||
               field.specifiers[0].name->last().identifier!=wp->name)return nullptr;
            const auto& x=field.declarators[0];const auto* dec=x.declarator;const auto* b=x.declared;
            if(!dec||dec->abstract||dec->nested||dec->attributes||!dec->pointers.empty()||!dec->suffixes.empty()||
               dec->pack!=PackPosition::None||!plain_name(dec->name)||dec->name->global||dec->name->components.size!=1||x.initializer||
               !b||b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
               !binding_identity(b)||!b->entity->owner||b->entity->owner->kind!=ScopeKind::Class||
               !b->entity->owner->entity||b->entity->owner->entity->kind!=EntityKind::Class)return nullptr;
            const auto* v=static_cast<const VariableEntity*>(b->entity);
            const auto* c=static_cast<const ClassEntity*>(v->owner->entity);
            const auto* m=v->data_member;
            if((cls&&cls!=c)||!v->member||v->is_static||v->is_mutable||v->member_initializer||v->alignment_request||
               !v->name||v->name!=dec->name->last().identifier||b->declared_in!=v->owner||!m||m->variable!=v||
               m->ordinal!=i||m->access!=Access::Public||m->bit_field||m->packed||m->overlapping)return nullptr;
            cls=c;fields[i]=m;
        }
        const auto* f=cls?cls->templ:nullptr;const auto* h=f?f->head:nullptr;
        if(!cls||!f||!h||f->role!=TemplateRole::Template||f->definition!=w||f->partials||f->partial_positions||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||!cls->scope||cls->scope->entity!=cls||!f->definition_parameters||
           cls->scope->parent!=f->definition_parameters||cls->name!=w->name->last().identifier||
           !cls->type||!checked_type(cls->type)||ClassOf(cls->type)!=cls||cls->key!=TokenKind::KW_UNION||
           cls->anonymous||!cls->complete||cls->not_aggregate||cls->user_declared_constructor||cls->inherits_constructors||
           cls->members_initialized||cls->dynamic||cls->polymorphic||cls->bases||cls->base_count||cls->dependent_bases||
           cls->has_conversion_functions||cls->packed||cls->may_alias||cls->pack||cls->alignment_request||
           cls->member_count!=2||cls->members!=fields[0]||fields[0]->next!=fields[1]||fields[1]->next||
           cls->last_member!=fields[1]||h->count!=2||h->trailing_pack!=2||!h->parameters)return nullptr;
        for(uint32_t i=0;i<2;++i)
            if(!selector_type_head(list->parameters[i],h->parameters[i],f->definition_parameters,i,false,
               h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr)||
               !same_type(fields[i]->variable->type,h->parameters[i]->type))return nullptr;
        const auto* e=graph_.names.find(cls->owner,cls->name);
        if(!e||!e->tag||!IsClassTemplate(e->tag)||e->tag->entity!=cls||e->tag->declared_in!=cls->owner)return nullptr;
        return cls;
    }
    bool type_only_mixed_union(const TemplateDecl& t) {
        const auto* cls=match_mixed_union_pattern(t);
        if(!cls||!mixed_union_patterns_.insert(cls).second||!type_only_patterns_.insert(cls).second)return false;
        ++out_.mixed_union_pattern_checks;return true;
    }
    // Only the actual provider result's selected union primary. No
    // mixed runtime map or generic union demand is enrolled.
    bool grouped_expected_storage_template(const TemplateDecl& t,const Scope* lexical) {
        if(!summaries_||!grouped_observation_||!grouped_expected_||
           !expected_provider_primary_[0]||!expected_provider_primary_[1])return false;
        const bool provider=grouped_expected_->provider;
        auto& declarations=provider?grouped_observation_->provider_storage_declarations:grouped_observation_->caller_storage_declarations;
        auto& members=provider?grouped_observation_->provider_storage_members:grouped_observation_->caller_storage_members;
        if(declarations)return false;
        const auto* first=provider?grouped_expected_->provider_plan.returns[0].storage:grouped_expected_->caller_plan.reads[0].storage;
        const auto* selected=first?ClassOf(first->type):nullptr;
        const auto* f=selected?selected->templ:nullptr;
        const auto* primary=f?f->pattern:nullptr;
        if(!primary||primary->owner!=lexical||!f||f->role!=TemplateRole::Specialization||
           f->dependent||f->partial||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->alias_stand_in||f->argument_count!=2||!f->arguments||
           !selected->complete||selected->key!=TokenKind::KW_UNION||selected->layout!=FactState::Done||
           selected->size!=16||selected->alignment!=8||selected->member_count!=2||
           selected->bases||selected->base_count||selected->dynamic||selected->contains_volatile||
           selected->packed||selected->pack||selected->may_alias||selected->alignment_request||
           !same_type(f->arguments[0],expected_provider_primary_[0]->argument)||
           !same_type(f->arguments[1],expected_provider_primary_[1]->argument))return false;
        const auto* value=selected->members;
        const auto* error=value?value->next:nullptr;
        if(!value||!error||error->next||selected->last_member!=error)return false;
        const DataMember* concrete[2]={value,error};
        for(unsigned i=0;i<2;++i) {
            const auto* m=concrete[i];const auto* v=m->variable;
            if(!v||v->kind!=EntityKind::Variable||v->owner!=selected->scope||m->ordinal!=i||m->offset||
               m->access!=Access::Public||m->bit_field||m->packed||m->overlapping||
               !same_type(v->type,f->arguments[i]))return false;
            const auto* variable=static_cast<const VariableEntity*>(v);
            if(!variable->member||variable->is_static||variable->is_mutable||variable->member_initializer||
               variable->alignment_request||variable->data_member!=m)return false;
        }
        if(provider) {
            for(const auto& row:grouped_expected_->provider_plan.returns)
                if(row.storage!=first||row.result!=expected_provider_primary_[0]->owner||
                   !row.active||row.active->data_member!=concrete[row.enumerator?1:0])return false;
        } else {
            for(const auto& row:grouped_expected_->caller_plan.reads)
                if(row.storage!=first||!row.owner||ClassOf(row.owner->type)!=expected_provider_primary_[0]->owner||
                   !row.active||row.guard_bit>1||row.active->data_member!=concrete[row.guard_bit?0:1])return false;
        }
        const auto* match=match_mixed_union_pattern(t);
        if(match!=primary)return false;
        const auto* p=primary->members;
        for(unsigned i=0;i<2;++i,p=p->next)
            if(!p||!p->variable||p->variable->name!=concrete[i]->variable->name)return false;
        ++declarations;members+=2;
        return true;
    }
    bool type_only_mixed_union_alias(const Binding* binding) {
        const auto* ty=binding?binding->type:nullptr;
        const auto* cls=ty&&ty->kind==TypeKind::Class&&!ty->cv?ClassOf(ty):nullptr;
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->argument_count!=2||!f->arguments||
           !mixed_union_patterns_.contains(f->pattern)||!binding->declared_in||binding->declared_in->kind!=ScopeKind::Namespace||
           !binding->entity||binding->entity->owner!=binding->declared_in||!same_type(ty,cls->type)||
           !cls->complete||cls->key!=TokenKind::KW_UNION||cls->member_count!=2||cls->bases||cls->base_count||
           cls->dynamic||cls->polymorphic||cls->user_declared_constructor||cls->not_aggregate||cls->members_initialized||
           cls->has_conversion_functions||cls->packed||cls->pack||cls->alignment_request||
           (cls->destructor&&(!cls->destructor->trivial||cls->destructor->deleted)))return false;
        const auto* a=f->arguments[0];const auto* b=f->arguments[1];
        const auto* record=b&&b->kind==TypeKind::Class&&!b->cv?ClassOf(b):nullptr;
        const auto* fields=record?checked_class(b):nullptr;
        if(!a||a->cv||!wide_unsigned(a)||!record||!wide_record_classes_.contains(record)||!fields||fields->size()!=2||
           !enum_type((*fields)[0]->variable->type)||!wide_unsigned((*fields)[1]->variable->type))return false;
        const auto* value=cls->members;const auto* error=value?value->next:nullptr;
        const auto* vp=f->pattern->members;const auto* ep=vp?vp->next:nullptr;
        if(!value||!error||error->next||cls->last_member!=error||!vp||!ep||
           !same_type(value->variable->type,a)||!same_type(error->variable->type,b)||
           value->variable->name!=vp->variable->name||error->variable->name!=ep->variable->name)return false;
        for(const auto* m:{value,error}) {
            if(!m->variable||m->variable->kind!=EntityKind::Variable||m->access!=Access::Public||m->bit_field||m->packed||m->overlapping||
               m->variable->owner!=cls->scope||m->variable->type->cv)return false;
            const auto* v=static_cast<const VariableEntity*>(m->variable);
            if(!v->member||v->is_static||v->is_mutable||v->member_initializer||v->data_member!=m)return false;
        }
        uint64_t size=0,align=0;
        // Ask actual semantic layout, and compare against actual independently
        // checked fixed record and observed physical finite layout.
        if(!analyzer_.object_layout(ty,size,align)||cls->layout!=FactState::Done||
           record->layout!=FactState::Done||size!=record->size||align!=record->alignment||
           size!=16||align!=8||cls->contains_volatile||value->offset||error->offset||
           value->ordinal||error->ordinal!=1||(*fields)[0]->offset||(*fields)[1]->offset!=64)return false;
        if(!mixed_union_shapes_.emplace(cls,MixedUnionShape{value,error,(*fields)[0],(*fields)[1]}).second)return false;
        ++out_.mixed_union_concrete_checks;++out_.object_layout_checks;return true;
    }
    void mixed_union_local(const VariableEntity* object,const Initializer* init,uint32_t loc,const MixedUnionShape& shape) {
        const auto* cls=ClassOf(object->type);const auto* value=init?init->expression:nullptr;
        if(edition_<20||object->type->cv||object->is_constexpr||object->is_mutable||object->alignment_request||object->constructor||
           !loops_.empty()||!init||(init->kind!=InitializerKind::Braced&&init->kind!=InitializerKind::Assign)||
           !value||value->kind!=ExprKind::BracedInit) {
            unknown(loc,"mixed storage requires one fresh designated immutable active alternative");return;
        }
        const auto& list=static_cast<const BracedInitList&>(*value);const auto* selected=list.union_member;
        if(list.has_c_designators||list.result_source||!list.facts||!same_type(list.facts->type,object->type)||
           list.facts->single_class_element||list.elements.size!=1||list.designators||
           (selected!=shape.value&&selected!=shape.error)) {
            unknown(loc,"mixed storage initializer lacks actual designated alternative identity");return;
        }
        const auto before=out_.findings.size();
        const auto cell=[&](const Expr* e,const Type* type) {
            if(!converted_to(e,type)||!wide_record_input(e,type))
                unknown(e?e->location:loc,"mixed storage requires actual full scalar literal/enumerator initialization");
            expr(e);
        };
        if(selected==shape.value)cell(list.elements[0],shape.value->variable->type);
        else {
            const auto* item=list.elements[0];
            if(!item||item->kind!=ExprKind::BracedInit) {unknown(loc,"mixed storage error requires actual complete braced record");return;}
            const auto& record=static_cast<const BracedInitList&>(*item);
            if(record.has_c_designators||record.designators||record.union_member||record.result_source||
               !record.facts||record.facts->single_class_element||!same_type(record.facts->type,shape.error->variable->type)||
               record.elements.size!=2) {unknown(loc,"mixed storage error lacks actual complete scalar record");return;}
            cell(record.elements[0],shape.kind->variable->type);cell(record.elements[1],shape.index->variable->type);
        }
        if(exhausted_||out_.findings.size()!=before)return;
        remember(object,{Origin::automatic,true,nullptr},loc);
        if(!active_unions_.emplace(object,selected).second){unknown(loc,"duplicate mixed active owner");return;}
        out_.checked_objects.push_back({function_,object,false,selected});
        ++out_.mixed_union_lifetime_checks;++out_.object_lifetime_checks;
        if(selected==shape.value)++out_.mixed_union_value_lifetimes;else ++out_.mixed_union_error_lifetimes;
    }
    struct MixedUnionAccess {const VariableEntity* owner;const DataMember* alternative;const DataMember* scalar;};
    MixedUnionAccess mixed_union_field(const Expr* e) const {
        const auto* root=bare(e);
        if(!root||root->kind!=ExprKind::Member||!root->facts||!root->facts->entity||root->facts->entity->kind!=EntityKind::Variable)return {};
        const auto& m=static_cast<const MemberExpr&>(*root);if(m.op!=TokenKind::OP_DOT)return {};
        const auto* leaf=static_cast<const VariableEntity*>(root->facts->entity);
        const auto* base=bare(m.base);const Expr* owner_expr=base;const VariableEntity* outer=leaf;
        const bool nested=base&&base->kind==ExprKind::Member;
        if(nested) {
            const auto& parent=static_cast<const MemberExpr&>(*base);
            if(parent.op!=TokenKind::OP_DOT||!base->facts||!base->facts->entity||
               base->facts->entity->kind!=EntityKind::Variable||base->facts->category!=ValueCategory::LValue||base->facts->conversion||
               !base->facts->type)return {};
            outer=static_cast<const VariableEntity*>(base->facts->entity);owner_expr=bare(parent.base);
        }
        const auto* o=named(owner_expr);
        if(!o||o->kind!=EntityKind::Variable||!o->type||o->type->cv||!owner_expr||!owner_expr->facts||
           owner_expr->facts->category!=ValueCategory::LValue||owner_expr->facts->conversion||!owner_expr->facts->type||
           owner_expr->facts->type->canonical!=o->type->canonical)return {};
        const auto* cls=ClassOf(o->type);const auto shape=mixed_union_shapes_.find(cls);const auto local=locals_.find(o);
        if(shape==mixed_union_shapes_.end()||local==locals_.end()||!local->second.admitted)return {};
        const auto& s=shape->second;
        if(!nested) {
            if(s.value->variable!=leaf||leaf->data_member!=s.value)return {};
            return {static_cast<const VariableEntity*>(o),s.value,s.value};
        }
        if(s.error->variable!=outer||outer->data_member!=s.error||base->facts->type->canonical!=outer->type->canonical)return {};
        const auto* field=leaf->data_member;
        if((field!=s.kind&&field!=s.index)||field->variable!=leaf||leaf->owner!=ClassOf(outer->type)->scope)return {};
        return {static_cast<const VariableEntity*>(o),s.error,field};
    }
    const Type* checked_mixed_union_member(const Expr* e,bool write,const MixedUnionAccess& access) {
        const auto* root=bare(e);
        if(write||!loops_.empty()||!wide_record_read_operands_.contains(root)) {
            unknown(root->location,"mixed storage active alternative is immutable and only direct scalar comparisons are proved");return nullptr;
        }
        const auto found=active_unions_.find(access.owner);
        if(found==active_unions_.end()||!found->second){unknown(root->location,"mixed storage active alternative is not proved");return nullptr;}
        if(found->second!=access.alternative){finding(root->location,"CXN1004","read of an inactive mixed union alternative",false);return nullptr;}
        const auto* actual=root->facts->type;const auto* field=access.scalar->variable;
        if(!actual||actual->cv||root->facts->category!=ValueCategory::LValue||!same_type(actual,field->type))return nullptr;
        ++out_.mixed_union_reads;++out_.member_access_checks;
        return actual;
    }

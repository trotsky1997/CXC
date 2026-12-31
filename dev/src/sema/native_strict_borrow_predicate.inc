// SPDX-License-Identifier: Apache-2.0
// A deferred compatibility predicate for borrowing an element from a
// different cv-qualified sequence. No pointer conversion, lifetime or
// specialized value is inferred from this declaration.
    struct BorrowOperands {
        const Scope *from,*target;
        const TemplateHead* head;
        const ClassEntity* equality=nullptr;
        const ClassEntity* immutable=nullptr;
        const ClassEntity* cv=nullptr;
    };
    bool borrow_visible(const BorrowOperands& op,const Name* n) {
        if(!n||n->global||!n->components.size||!n->components[0].identifier)return false;
        const auto* id=n->components[0].identifier;
        if(!element_lookup(op.from,op.target,id,n->location,op.head->ordinal))return false;
        const auto* entry=graph_.names.find(op.target,id);
        const auto* b=entry?entry->type:nullptr;
        return b&&!entry->value&&b->ordinal&&b->ordinal<op.head->ordinal&&b->declared_in==op.target&&
            b->name==id&&!b->introduced_by_using&&!b->invisible;
    }
    bool borrow_cv(BorrowOperands& op,const TemplateArgument& a,unsigned i) {
        if(a.pack||a.expression||!a.type)return false;
        const auto* n=transform_name(a.type);
        if(!borrow_visible(op,n)||n->typename_keyword||n->dependent_qualifier||
           !invoke_component(n->last(),1)||!selector_written_type_arg(n->last().arguments[0],op.head->parameters[i]->name))
            return false;
        const auto* cls=transform_named_alias(n,op.target);
        const auto it=cv_compositions_.find(cls);
        if(it==cv_compositions_.end()||it->second.ref_first||!transform_mask(it->second.inner,transform_volatile)||
           !transform_mask(it->second.outer,transform_const))return false;
        if(op.cv&&op.cv!=cls)return false;
        op.cv=cls;
        return true;
    }
    bool borrow_guard(BorrowOperands& op,const Expr* e,unsigned i) {
        const auto* id=op.head->parameters[i]->name;
        const auto* n=e&&!e->facts&&!e->adl_only?expected_id(e):nullptr;
        if(!borrow_visible(op,n)||!n->dependent_qualifier||n->typename_keyword||
           !invoke_component(n->components[0],1)||!invoke_component(n->last(),0))return false;
        const auto* cls=reference_or_operand(e,op.target,id,UnaryPredicateKind::Const);
        if(!cls||(op.immutable&&op.immutable!=cls))return false;
        op.immutable=cls;
        return true;
    }
    bool borrow_match(BorrowOperands& op,const Expr* e,bool clean) {
        const auto* n=e&&!e->facts&&!e->adl_only?expected_id(e):nullptr;
        if(!borrow_visible(op,n)||!n->dependent_qualifier||n->typename_keyword||n->components.size!=2||
           !invoke_component(n->components[0],2)||!invoke_component(n->last(),0))return false;
        const auto& part=n->components[0];
        const auto* b=graph_.names.find(op.target,part.identifier)->type;
        if(!b->entity||b->entity->kind!=EntityKind::Class||!IsClassTemplate(b))return false;
        const auto* cls=static_cast<const ClassEntity*>(b->entity);
        const auto it=same_type_patterns_.find(cls);
        if(it==same_type_patterns_.end()||!it->second.partial||!invoke_tag(cls,op.target,part)||
           n->last().identifier!=predicate_value_name(cls)||(op.equality&&op.equality!=cls))return false;
        op.equality=cls;
        const auto& args=part.arguments;
        if(!clean)return borrow_cv(op,args[0],0)&&borrow_cv(op,args[1],1);
        const auto* id=op.head->parameters[0]->name;
        if(!op.cv||!selector_written_type_arg(args[0],id)||args[1].pack||args[1].expression)return false;
        const auto* removal=transform_name(args[1].type);
        if(!borrow_visible(op,removal))return false;
        if(!removal->typename_keyword||removal->components.size!=2||!invoke_component(removal->components[0],1)||
           !invoke_component(removal->last(),0))return false;
        if(transform_named_class(removal,op.target)!=cv_compositions_.at(op.cv).inner)return false;
        return selector_written_type_arg(removal->components[0].arguments[0],id);
    }
    std::unordered_set<const Entity*> borrow_predicates_;
    bool borrow_predicate(const VariableEntity* v,const Binding* b,const TemplateHead* h,const Expr* init) {
        const auto* owner=v->owner;
        const auto* target=owner->parent;
        if(!target||target->kind!=ScopeKind::Namespace||h->count!=2||h->trailing_pack!=2||
           !h->ordinal||!b->ordinal||b->introduced_by_using||b->hidden||b->invisible||
           v->templ->parameters->directives||!isolated_at(owner,h->ordinal)||!isolated_at(target,h->ordinal)||
           !v->is_inline||v->constant!=ConstantState::Unknown||v->templ->state!=FactState::NotStarted||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h))return false;
        const auto* both=iterator_binary(init,TokenKind::OP_LAND);
        const auto* first=both?iterator_binary(both->left,TokenKind::OP_LAND):nullptr;
        const auto* guard=first?iterator_binary(bare(first->right),TokenKind::OP_LOR):nullptr;
        BorrowOperands op{v->templ->parameters,target,h};
        if(!guard)return false;
        if(!borrow_match(op,first->left,false))return false;
        if(!borrow_guard(op,extent_negation(guard->left),0))return false;
        if(!borrow_guard(op,guard->right,1))return false;
        if(!borrow_match(op,both->right,true))return false;
        if(!inert_shape_values_.insert(v).second||!borrow_predicates_.insert(v).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }

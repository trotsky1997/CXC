// SPDX-License-Identifier: Apache-2.0
// A lookup in the completed graph can already see a later definition.
// Bind that forward to a single independent definition in this
// traversal via the same tag and every owned field. No layout, use,
// body or other declaration is admitted by that association.
    struct PendingCompletion { const Binding* tag; uint32_t location; };
    std::unordered_map<const ClassEntity*,PendingCompletion> pending_classes_;
    const ClassEntity* completion_identity(const Name* n,const Scope* home,TokenKind key) {
        if(!plain_name(n)||n->qualified()||n->typename_keyword||!invoke_component(n->last(),0)||
           !home||home->kind!=ScopeKind::Namespace||key!=TokenKind::KW_CLASS)return nullptr;
        const auto* slot=graph_.names.find(home,n->last().identifier);
        const auto* tag=slot?slot->tag:nullptr;
        if(!tag||slot->type!=tag||slot->value||slot->functions||tag->kind!=BindingKind::Type||
           tag->name!=n->last().identifier||!tag->entity||tag->entity->kind!=EntityKind::Class||
           !tag->ordinal||!isolated_at(home,tag->ordinal)||tag->declared_in!=home||tag->hidden||
           tag->invisible||tag->introduced_by_using||tag->dependent||!binding_identity(tag))return nullptr;
        const auto* cls=static_cast<const ClassEntity*>(tag->entity);
        if(!cls->complete||cls->key!=key||cls->templ||cls->owner!=home||cls->name!=tag->name||
           cls->anonymous||!cls->scope||cls->scope->kind!=ScopeKind::Class||cls->scope->entity!=cls||
           cls->scope->parent!=home||cls->dependent_bases||cls->pack||cls->packed||cls->may_alias||
           cls->alignment_request||!cls->members||!cls->member_count||!checked_type(cls->type)||
           cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||cls->type->cv||cls->type->dependence==2||
           cls->type->target!=target_model::Target::Linux||cls->type->transparent_union())return nullptr;
        return cls;
    }
    bool completion_fields(const ClassSpecifier& w,const ClassEntity* cls,const Binding* tag) {
        if(w.attributes||w.pack||w.storage||w.members.empty()||!w.first_token||w.end_token<=w.first_token)
            return false;
        const auto* next=cls->members;
        unsigned previous=tag->ordinal;
        unsigned count=0;
        for(const auto* d:w.members) {
            if(!d||!step(d->location))return false;
            if(d->kind!=DeclKind::Simple)continue;
            for(const auto& x:static_cast<const SimpleDecl&>(*d).declarators) {
                if(!step(d->location))return false;
                const auto* b=x.declared;
                if(!b||!b->entity||b->entity->kind!=EntityKind::Variable)continue;
                const auto* v=static_cast<const VariableEntity*>(b->entity);
                if(v->is_static)continue;
                if(!next||next->ordinal!=count||next->variable!=v||next!=v->data_member||!v->member||
                   !v->name||!v->type||v->owner!=cls->scope||b->name!=v->name||b->declared_in!=cls->scope||
                   b->ordinal<=previous||b->kind!=BindingKind::Variable||b->invisible||b->hidden||
                   b->introduced_by_using||!binding_identity(b))return false;
                const auto* named=graph_.names.find(cls->scope,b->name);
                if(!named||named->value!=b||named->functions||(!next->next&&next!=cls->last_member))return false;
                ++count;
                previous=b->ordinal;
                next=next->next;
            }
        }
        return !next&&count==cls->member_count;
    }
    bool completed_class_forward(const ClassDecl& d,const Scope* home) {
        const auto& spec=d.specifier;
        if(spec.kind!=DeclSpecKind::Elaborated||summaries_||grouped_observation_||allocation_role_||
           unexpected_enrolled_||expected_provider_witness_||analyzer_.c_source())return false;
        const auto* cls=completion_identity(spec.name,home,spec.keyword);
        if(!cls||pending_classes_.size()>=1024)return false;
        const auto* tag=graph_.names.find(home,cls->name)->tag;
        return pending_classes_.emplace(cls,PendingCompletion{tag,d.location}).second;
    }
    void observe_completed_class(const ClassDecl& d,const Scope* home) {
        const auto& spec=d.specifier;
        if(pending_classes_.empty()||spec.kind!=DeclSpecKind::Class||!spec.class_specifier)return;
        const auto& w=*spec.class_specifier;
        const auto* cls=completion_identity(w.name,home,w.key);
        if(!cls)return;
        const auto found=pending_classes_.find(cls);
        if(found==pending_classes_.end()||found->second.tag!=graph_.names.find(home,cls->name)->tag||
           !completion_fields(w,cls,found->second.tag))return;
        pending_classes_.erase(found);
        ++out_.lookup_identity_checks;
    }
    void finish_class_completions() {
        if(pending_classes_.empty())return;
        const auto* first=&pending_classes_.begin()->second;
        for(const auto& entry:pending_classes_) {
            if(!step(entry.second.location))return;
            if(entry.second.tag->ordinal<first->tag->ordinal)first=&entry.second;
        }
        unknown(first->location,"unpaired or unsupported complete class forward declaration");
    }

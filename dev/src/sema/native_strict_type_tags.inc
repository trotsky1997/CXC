// SPDX-License-Identifier: Apache-2.0
// Plain empty type tags may inherit one previously verified tag. This
// records a type identity only, never a subobject layout or lifetime.
    std::unordered_map<const ClassEntity*,const ClassEntity*> type_tags_;
    static bool idle_empty_record(const ClassEntity* c,bool pattern=false) {
        const auto* d=c?c->destructor:nullptr;
        return c&&c->complete&&c->empty&&!c->anonymous&&!c->dynamic&&!c->polymorphic&&!c->dependent_bases&&
            !c->members&&!c->member_count&&!c->last_member&&!c->user_declared_constructor&&!c->inherits_constructors&&
            !c->members_initialized&&!c->default_constructor&&!c->copy_constructor&&!c->move_constructor&&
            !c->copy_assignment&&!c->move_assignment&&!c->implicit_default_constructor&&!c->has_conversion_functions&&
            !c->pack&&!c->packed&&!c->may_alias&&!c->alignment_request&&c->layout==FactState::NotStarted&&
            (pattern?!d:d&&d->owner==c->scope&&d->implicit&&d->trivial&&!d->deleted&&!d->used&&!d->definition_demanded&&
                         !d->demands&&!d->demand_node);
    }
    bool inert_type_tag(const ClassDecl& d,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||!w->members.empty()||w->attributes||
           w->storage||w->pack||!plain_name(w->name)||w->name->qualified()||
           w->bases.size>1||w->has_base_clause!=!w->bases.empty())return false;
        const auto* entry=graph_.names.find(owner,w->name->last().identifier);
        const auto* b=entry?entry->tag:nullptr;
        if(!b||entry->type!=b||entry->value||b->kind!=BindingKind::Type||b->introduced_by_using||b->dependent||
           b->hidden||b->invisible||b->declared_in!=owner||!b->entity||b->entity->kind!=EntityKind::Class||
           !binding_identity(b))return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        if(!idle_empty_record(c)||c->owner!=owner||c->templ||c->key!=w->key||c->name!=b->name||
           c->name!=w->name->last().identifier||!c->scope||c->scope->parent!=owner||c->scope->entity!=c||
           c->scope->kind!=ScopeKind::Class||c->scope->bindings||c->scope->directives||c->storage||
           c->base_count!=w->bases.size||!checked_type(c->type)||c->type->kind!=TypeKind::Class||c->type->cv||ClassOf(c->type)!=c||
           c->type->target!=target_model::Target::Linux||c->type->transparent_union())return false;
        const ClassEntity* parent=nullptr;
        if(w->bases.size) {
            const auto& written=w->bases[0];
            const auto* base=c->bases;
            if(written.pack||written.dependent||written.is_virtual||written.virtual_first||
               (written.has_access&&written.access!=TokenKind::KW_PUBLIC)||!base||c->last_base!=base||base->next||
               base->dependent||base->is_virtual||base->access!=Access::Public||!base->base||
               base->base->kind!=EntityKind::Class)return false;
            parent=static_cast<const ClassEntity*>(base->base);
            if(parent->owner!=owner||!type_tags_.contains(parent)||!expected_param_name(written.name,parent->name))return false;
        }else if(c->bases||c->last_base)return false;
        if(!type_tags_.emplace(c,parent).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }

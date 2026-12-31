// SPDX-License-Identifier: Apache-2.0
// Two incomplete primaries. Exactly one partial may supply either a width
// or the element behind a deferred assertion. Neither may be instantiated.
    struct ExtentProjection { bool indexed;const ClassEntity* record=nullptr; };
    struct ExtentBase { const ClassEntity* identity;const TemplateParameterEntity* width; };
    std::unordered_map<const ClassEntity*,ExtentProjection> extent_projections_;
    std::unordered_map<unsigned,ExtentBase> extent_bases_;
    // A counted dependent key may be shared by comparisons, projections
    // and accessors. Reject the saturating sentinel even when the apparent
    // number of source requests would exactly account for that sentinel.
    bool extent_use(const ClassEntity* form,unsigned location,unsigned count=1) {
        const auto* f=form->templ;
        if(f->dependent_repeats==UINT8_MAX) {
            unknown(location,"saturated dependent request count for fixed extent");return false;
        }
        auto [it,first]=record_formations_.emplace(form,count-1);
        if(first)return f->specialization_location==location;
        if(it->second>=UINT8_MAX-count)return false;
        it->second+=count;
        return true;
    }
    bool extent_projection_complete() {
        if(!extent_bases_.empty())return false;
        if(!extent_returns_.empty()||!extent_checks_.empty())return false;
        for(const auto& [f,x]:extent_conversions_)
            if(!step(UINT32_MAX)||definitions_.contains(f)||template_patterns_.contains(f)||
               !extent_readers_.contains(x.record))return false;
        for(const auto& [f,access]:extent_accesses_)
            if(!step(UINT32_MAX)||definitions_.contains(f)||template_patterns_.contains(f)||
               !extent_readers_.contains(access.record))return false;
        // An unrelated unindexed partial (possibly declared in another
        // header) must block the unit, not the earlier forward declaration.
        for(const auto& [primary,projection]:extent_projections_)
            if(!step(UINT32_MAX)||primary->templ->partials||!projection.record||!extent_readers_.contains(projection.record))return false;
        return true;
    }
    // Match the written base at its own specialization site, including
    // the actual deduplicated semantic key. Do not request its definition.
    bool extent_base_instance(const SpecializationKey& key,const ClassEntity* c,const ClassEntity* primary) {
        const auto* f=c->templ;
        const auto pos=extent_bases_.find(f->specialization_location);
        if(pos==extent_bases_.end()||primary!=pos->second.identity||!record_form_identity(primary,c,false)||
           key.count!=2||key.arguments!=f->arguments||f->dependent_repeats||
           !same_type(f->arguments[0],pos->second.width->value_type)||
           !value_parameter_identity(f->arguments[1],pos->second.width))return false;
        extent_bases_.erase(pos);
        return true;
    }
    bool extent_forward(const TemplateDecl& t,const Scope* owner,const DeclSpecifier& d) {
        const auto* name=d.name;
        if(d.keyword!=TokenKind::KW_STRUCT||!plain_name(name)||name->qualified()||name->typename_keyword)return false;
        const auto* entry=graph_.names.find(owner,name->last().identifier);
        const auto* b=entry?entry->type:nullptr;
        if(!b||entry->tag!=b||entry->value||b->hidden||b->invisible||b->introduced_by_using||
           !IsClassTemplate(b)||!b->entity||b->entity->kind!=EntityKind::Class||b->declared_in!=owner)return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        const auto* f=c->templ;const auto* h=f?f->head:nullptr;
        const bool indexed=t.parameters->parameters.size==2;
        if(!h||!h->ordinal||h->ordinal>=b->ordinal||h->target!=TemplateTarget::Type||c->owner!=owner||
           c->key!=d.keyword||!checked_type(c->type)||!same_type(b->type,c->type)||ClassOf(c->type)!=c||
           c->type->cv||c->complete||c->scope||c->members||c->bases||c->layout!=FactState::NotStarted||
           f->role!=TemplateRole::Template||f->definition||f->definition_parameters||f->pattern||
           f->partial||f->partial_positions!=(indexed?2u:1u)||f->alias_stand_in||
           f->argument_count||f->arguments||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           !sequence_head(t,h,owner,1,false,false,false,indexed?IndexKind::Indexed:IndexKind::Storage))return false;
        if(!extent_projections_.emplace(c,ExtentProjection{indexed}).second||!type_only_patterns_.insert(c).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool extent_base(const ClassEntity* c,const ClassSpecifier& w,const TemplateParameterEntity* width) {
        if(!w.has_base_clause||w.bases.size!=1||!w.members.empty()||!invoke_base(w.bases[0],true))return false;
        const auto* n=w.bases[0].name;
        const auto* home=c->owner;
        const auto limit=c->templ->definition_ordinal;
        if(n->components.size!=1||!invoke_component(n->last(),2)||
           !element_lookup(c->templ->definition_parameters,home,n->last().identifier,n->location,limit))return false;
        const auto* e=graph_.names.find(home,n->last().identifier);
        const auto* b=e?e->type:nullptr;
        if(!b||b!=e->tag||e->value||b->hidden||b->invisible||!b->ordinal||b->ordinal>=limit||
           b->declared_in!=home||!IsClassTemplate(b)||!b->entity||b->entity->kind!=EntityKind::Class)return false;
        const auto* base=static_cast<const ClassEntity*>(b->entity);
        if(!inert_value_patterns_.contains(base)||b->introduced_by_using!=(base->owner!=home)||
           !invoke_tag(base,base->owner,n->last())||!same_type(base->type,b->type))return false;
        const auto& args=n->last().arguments;
        if(args[0].pack||args[0].expression||!args[0].type||!sequence_value(args[1],width->name)||
           !sequence_index_type(transform_name(args[0].type),c->templ->definition_parameters,home,limit,
                                width->value_type,IndexKind::Storage))return false;
        return extent_bases_.emplace(n->last().location,ExtentBase{base,width}).second;
    }
    static bool extent_assertion(const Decl* d,const Identifier* index,const Identifier* size) {
        const auto* test=iterator_binary(shape_assertion(d),TokenKind::OP_LT);
        return test&&iterator_id(test->left,index)&&iterator_id(test->right,size);
    }
    bool extent_index_alias(const ClassEntity* c,const ClassSpecifier& w) {
        const auto* p=c->templ->head->parameters;
        if(w.has_base_clause||!w.bases.empty()||w.members.size!=2||!w.members[1]||w.members[1]->kind!=DeclKind::Alias||
           !extent_assertion(w.members[0],p[0]->name,p[2]->name))return false;
        const auto& alias=static_cast<const AliasDecl&>(*w.members[1]);
        return !alias.attributes&&iterator_alias_binding(c,alias.declared,alias.name)&&
            expected_param_name(transform_name(alias.type),p[1]->name)&&same_type(alias.declared->type,p[1]->type);
    }
    bool extent_projection(const TemplateDecl& t,const Scope* owner) {
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        if(spec.kind==DeclSpecKind::Elaborated)return extent_forward(t,owner,spec);
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(!w||!w->name||w->name->components.size!=1||!w->name->last().has_arguments||extent_projections_.empty())
            return false;
        const auto* c=shape_skeleton(t,owner,w);
        const auto* f=c?c->templ:nullptr;
        if(!f||!f->pattern||!f->arguments||f->pattern->owner!=owner)return false;
        const auto it=extent_projections_.find(f->pattern);
        if(it==extent_projections_.end()||it->second.record)return false;
        const unsigned i=it->second.indexed;
        if(f->argument_count!=i+1||!sequence_id(w->name->last(),f->pattern,i+1)||
           !sequence_head(t,f->head,owner,1,true,false,false,i?IndexKind::Indexed:IndexKind::Storage))return false;
        const auto* p=f->head->parameters;
        const auto& args=w->name->last().arguments;
        if(i&&(!sequence_value(args[0],p[0]->name)||!value_parameter_identity(f->arguments[0],p[0])||
               !same_type(p[0]->value_type,f->pattern->templ->head->parameters[0]->value_type)))return false;
        const auto* n=transform_name(args[i].type);
        const auto* type=f->arguments[i];
        const auto* form=checked_type(type)&&type->kind==TypeKind::Class&&!type->cv?ClassOf(type):nullptr;
        const auto* record=form&&form->templ?form->templ->pattern:nullptr;
        if(!record||record->owner!=owner||!extent_readers_.contains(record)||
           !same_type(p[i+1]->value_type,extent_readers_.at(record).width)||
           args[i].pack||args[i].expression||!n||n->global||n->dependent_qualifier||n->typename_keyword||
           n->components.size!=1||!sequence_id(n->last(),record,2)||!record_form_identity(record,form,!i)||
           !element_lookup(f->definition_parameters,owner,record->name,n->location,f->definition_ordinal)||
           !invoke_tag(record,owner,n->last()))return false;
        const auto& a=n->last().arguments;
        if(!selector_written_type_arg(a[0],p[i]->name)||!sequence_value(a[1],p[i+1]->name)||
           !same_type(form->templ->arguments[0],p[i]->type)||!value_parameter_identity(form->templ->arguments[1],p[i+1]))
            return false;
        if(i?!extent_index_alias(c,*w):!extent_base(c,*w,p[1]))return false;
        if(!extent_use(form,n->last().location))return false;
        it->second.record=record;
        ++out_.lookup_identity_checks;
        return type_only_patterns_.insert(c).second;
    }

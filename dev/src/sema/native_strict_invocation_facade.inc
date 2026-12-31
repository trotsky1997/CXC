// SPDX-License-Identifier: Apache-2.0
// Reconcile the actual dependent base type and the exact owner/positions
// of every forwarded argument. No specialization may be materialized.
    bool invoke_tag(const ClassEntity* c,const Scope* owner,const NameComponent& part) {
        if(c->owner!=owner||c->name!=part.identifier)return false;
        const auto* e=graph_.names.find(owner,c->name);
        const auto* tag=e?e->tag:nullptr;
        return tag&&IsClassTemplate(tag)&&tag->entity==c&&tag->declared_in==owner&&!tag->introduced_by_using;
    }
    const ClassEntity* invoke_result_id(const NameComponent& part,const Type* ty,const Scope* owner,
                                        const TemplateHead* h) {
        if(!invoke_component(part,2))return nullptr;
        const auto* c=invocation_instance(ty,2);
        const auto* f=c?c->templ:nullptr;
        if(!f||!invoke_results_.contains(f->pattern)||!invoke_tag(f->pattern,owner,part))return nullptr;
        for(unsigned i=0;i<2;++i)
            if(!invoke_argument(part.arguments[i],f->arguments[i],h->parameters[h->count-2+i]))return nullptr;
        shape_delegates_.insert(c);
        return invoke_results_.at(f->pattern);
    }
    bool invoke_wrapper(const TemplateDecl& t,const ClassEntity* cls,const ClassSpecifier* w) {
        const auto* f=cls->templ;const auto* h=f->head;
        if(!w->has_base_clause||f->partials||f->partial_positions||h->trailing_pack!=h->count-1||
           !shape_pattern_head(t,h,f->definition_parameters,cls->owner,cls->owner))return false;
        const auto& wb=w->bases[0];const auto* n=wb.name;
        if(!invoke_base(wb,true)||(n->components.size!=1&&n->components.size!=2)||
           !invoke_component(n->last(),3)||graph_.names.find(f->definition_parameters,n->components[0].identifier))return false;
        const auto* c=invocation_instance(graph_.logical_or_bases.find(&wb),3);
        const auto* base=c?c->templ:nullptr;
        const auto& args=n->last().arguments;
        if(!base||!selector_void_default(args[0].type)||args[0].expression||args[0].pack||
           !base->arguments[0]||!IsVoid(base->arguments[0])||base->arguments[0]->cv||
           !invoke_argument(args[1],base->arguments[1],h->parameters[0]))return false;
        const auto* primary=base->pattern;
        const auto* owner=n->components.size==1?cls->owner:invoke_namespace(cls->owner,n->components[0],f->definition_ordinal);
        if(!owner||!invoke_tag(primary,owner,n->last()))return false;
        const ClassEntity* predicate=nullptr;
        if(n->components.size==1) {
            if(h->count!=2||!invoke_conversions_.contains(primary)||
               !invoke_argument(args[2],base->arguments[2],h->parameters[1]))return false;
            predicate=inert_shape_predicates_.at(primary);
        }else{
            auto it=invoke_selectors_.find(primary);
            if(it==invoke_selectors_.end()||!it->second.member)return false;
            predicate=it->second.predicate;
            if(predicate) {
                const auto* nested=invocation_name(args[2].type);
                if(h->count!=3||args[2].expression||args[2].pack||!nested||nested->global||
                   nested->typename_keyword||nested->components.size!=1||
                   graph_.names.find(f->definition_parameters,nested->last().identifier))return false;
                const auto* origin=invoke_result_id(nested->last(),base->arguments[2],cls->owner,h);
                auto source=invoke_selectors_.find(origin);
                if(source==invoke_selectors_.end()||source->second.member!=it->second.member||
                   origin->owner!=primary->owner||!invoke_conversions_.insert(cls).second)return false;
            }else if(h->count!=2||!invoke_argument(args[2],base->arguments[2],h->parameters[1])||
                     !invoke_results_.emplace(cls,primary).second)return false;
            it->second.wrapped=true;
        }
        if(predicate&&!inert_shape_predicates_.emplace(cls,predicate).second)return false;
        shape_delegates_.insert(c);
        return true;
    }
    std::unordered_map<const AliasTemplateEntity*,const ClassEntity*> invoke_aliases_;
    bool invoke_alias(const TemplateDecl& t,const Scope* owner) {
        if(invoke_results_.empty()||t.parameters->parameters.size!=2||!step(t.location))return false;
        const auto& a=static_cast<const AliasDecl&>(*t.declaration);
        const auto* n=invocation_name(a.type);
        const auto* b=a.declared;
        if(!a.name||a.attributes||!n||n->global||!n->typename_keyword||n->components.size!=2||
           !invoke_component(n->last(),0)||!b||b->kind!=BindingKind::TypeAlias||b->aligned_alias||
           b->introduced_by_using||b->name!=a.name||b->declared_in!=owner||!b->entity||
           b->entity->kind!=EntityKind::AliasTemplate||b->entity->owner!=owner||!same_type(b->type,b->entity->type))return false;
        const auto* entry=graph_.names.find(owner,a.name);
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);const auto* h=alias->head;
        if(!entry||entry->type!=b||!h||!h->parameters||h->count!=2||h->trailing_pack!=1||alias->discarded||
           !h->parameters[0]||!shape_pattern_head(t,h,h->parameters[0]->owner,owner,owner)||
           graph_.names.find(h->parameters[0]->owner,n->components[0].identifier))return false;
        const auto* ty=alias->type;
        const auto* p=ty&&ty->kind==TypeKind::TemplateParameter&&!ty->cv&&ty->entity&&
            ty->entity->kind==EntityKind::TemplateParameter?static_cast<const TemplateParameterEntity*>(ty->entity):nullptr;
        if(!p||p->non_type||p->pack||p->template_template||p->pending||p->expression||!p->canonical||
           p->name!=n->last().identifier||!p->qualifier||!same_type(ty,p->type)||!checked_type(ty)||
           p->name!=p->canonical->name||!same_type(p->qualifier,p->canonical->qualifier))return false;
        const auto* origin=invoke_result_id(n->components[0],p->qualifier,owner,h);
        if(!origin||invoke_selectors_.at(origin).member!=p->name)return false;
        ++out_.lookup_identity_checks;
        invoke_aliases_.emplace(alias,ClassOf(p->qualifier)->templ->pattern);
        return true;
    }

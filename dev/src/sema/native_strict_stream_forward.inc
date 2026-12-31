// SPDX-License-Identifier: Apache-2.0
// Forward declarations with dependent character and allocator defaults.
// Reconcile the lexical argument, the already-typed default and both
// lookup keys of every alias. Never instantiate a type to validate it.
    bool stream_policy_defaults(const TemplateDecl& t,const ClassEntity* primary,
                                const ClassEntity* traits,const ClassEntity* allocator,bool later) {
        const auto* f=primary?primary->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        const unsigned count=allocator?3u:2u;
        if(!h||!traits||traits==allocator||!h->ordinal||h->count!=count||h->trailing_pack!=count||
           h->target!=TemplateTarget::Type||!h->parameters||!h->parameters[0]||!h->defaults||
           !h->default_scopes||h->default_scopes[0]||h->defaults[0]||!h->defaults[1]||
           !t.parameters||t.parameters->parameters.size!=count||t.kind!=DeclKind::Template||
           TemplateConstraint(t)||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           !t.declaration||t.declaration->kind!=DeclKind::Class)return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* home=primary->owner;
        const auto* id=spec.kind==DeclSpecKind::Elaborated?spec.name:nullptr;
        const auto* block=h->default_scopes[1];
        const auto added=NativeStrictTemplateAudit::default_point(analyzer_,h,1);
        const auto point=later?added:h->ordinal;
        if(!home||home->kind!=ScopeKind::Namespace||primary->key!=TokenKind::KW_CLASS||
           !point||!isolated_at(home,point)||
           !block||block->kind!=ScopeKind::TemplateParameters||block->parent!=home||block->directives||
           later!=(block!=h->parameters[0]->owner)||later!=(added!=0)||
           spec.keyword!=TokenKind::KW_CLASS||
           !plain_name(id)||id->qualified()||id->typename_keyword||!invoke_tag(primary,home,id->last()))
            return false;
        const auto* b=block->bindings;
        const auto* first=t.parameters->parameters[0];
        if(!first||!first->name)return false;
        unsigned previous=0;
        for(unsigned i=0;i<count;++i,b=b->next) {
            const auto* p=h->parameters[i];
            const auto* w=t.parameters->parameters[i];
            if(!step(t.location)||!w||!p||!b||!b->name||w->name!=b->name||!b->ordinal||
               b->ordinal<=previous||b->ordinal>point||b->kind!=BindingKind::Type||!b->entity||
               b->entity->kind!=EntityKind::TemplateParameter||b->invisible||b->hidden||
               b->introduced_by_using||b->declared_in!=block||p->depth||p->index!=i||
               p->template_template||p->pack||p->non_type||!p->canonical||
               w->kind!=TemplateParameterKind::Type||(w->key!=TokenKind::KW_CLASS&&w->key!=TokenKind::KW_TYPENAME)||
               w->pack||w->parameters||w->declarator||
               !w->specifiers.empty()||w->default_type!=h->defaults[i]||w->default_value||
               (h->default_values&&h->default_values[i]))return false;
            const auto* local=static_cast<const TemplateParameterEntity*>(b->entity);
            const auto* binding=graph_.names.find(block,w->name);
            if(!binding||binding->type!=b||binding->tag||binding->value||binding->functions||
               local->canonical!=p->canonical||local->owner!=block||local->name!=w->name||
               !same_type(local->type,p->type)||!same_type(b->type,p->type)||local->depth||
               (!later&&local!=p)||!checked_type(p->type)||p->type->cv||
               p->type->kind!=TypeKind::TemplateParameter)return false;
            auto required=*w;
            required.default_type=nullptr;
            if(!selector_type_head(&required,local,block,i,false,nullptr,nullptr))return false;
            if(i) {
                const auto* expected=i==1?traits:allocator;
                const auto* n=invocation_name(h->defaults[i]);
                const auto* c=NativeStrictTemplateAudit::default_class(analyzer_,h,i);
                const auto* d=c?c->templ:nullptr;
                if(!expected||expected==primary||expected->owner!=home||!expected->templ||
                   !expected->templ->head||expected->templ->head->count!=1||
                   !n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
                   !invoke_component(n->last(),1)||!invoke_tag(expected,home,n->last())||
                   !selector_written_type_arg(n->last().arguments[0],first->name)||
                   h->default_scopes[i]!=block||NativeStrictTemplateAudit::default_point(analyzer_,h,i)!=added||
                   !d||d->pattern!=expected||d->role!=TemplateRole::Specialization||
                   !d->dependent||!d->primary_arguments||d->partial||d->argument_count!=1||!d->arguments||
                   !same_type(d->arguments[0],h->parameters[0]->type)||d->definition||d->definition_parameters||
                   d->explicit_specialization||d->explicit_instantiation||d->extern_instantiation||d->alias_stand_in||
                   d->definition_state!=FactState::NotStarted||c->scope||c->complete||c->layout!=FactState::NotStarted||
                   analyzer_.existing_unary_class_specialization(expected,h->parameters[0]->type)!=c)return false;
                const auto* tag=graph_.names.find(home,expected->name)->tag;
                if(!tag->ordinal||tag->ordinal>=b->ordinal||tag->hidden||tag->invisible)return false;
                for(unsigned j=0;j<i;++j)if(t.parameters->parameters[j]->name==expected->name)return false;
            }
            previous=b->ordinal;
        }
        // The final binding re-introduces the same class in this head.
        // It retains the first declaration's ordinal even in a merge.
        return b&&!b->next&&b->entity==primary&&b->name==primary->name&&b->kind==BindingKind::Type&&
            !b->hidden&&!b->invisible&&!b->introduced_by_using&&b->ordinal>h->ordinal&&
            (!later||b->ordinal<added)&&same_type(b->type,primary->type);
    }

    // Distinguish source requests from cache entries. Each default forms
    // one dependent policy. Each alias forms a short and a full key for the
    // same outer class plus one concrete request per omitted argument.
    struct ForwardStreams {
        struct Head {
            const ClassEntity* alias[2]{};
            unsigned keys[2]{};
            bool projection=false;
        };
        struct Requests {
            const ClassEntity* primary=nullptr;
            const ClassEntity* dependent=nullptr;
            const ClassEntity* concrete[2]{};
            unsigned defaults=0,substitutions[2]{};
            unsigned first=0;
            bool substituted_first[2]{};
        } policy[2];
        std::unordered_map<const ClassEntity*,Head> heads;
    } streams_;
#include "sema/native_strict_stream_completion.inc"
    bool stream_forward_declaration(const TemplateDecl& t,const ClassEntity* cls) {
        const auto* f=cls->templ;
        const auto* h=f->head;
        // All heads form the same dependent policy. The next request
        // would saturate its repeat counter and lose exactness.
        const bool completion=f->definition&&stream_paired_primary(cls);
        if(streams_.heads.size()>=UINT8_MAX||cls->key!=TokenKind::KW_CLASS||
           (!completion&&(cls->scope||cls->complete||f->definition||f->definition_parameters))||
           cls->layout!=FactState::NotStarted||f->dependent||
           f->partial_positions||f->partials||h->count<2||h->count>3)return false;
        const ClassEntity* defaults[2]{};
        const ClassEntity* policies[2]{};
        for(unsigned i=0;i<h->count-1;++i) {
            const auto* c=NativeStrictTemplateAudit::default_class(analyzer_,h,i+1);
            const auto* p=c&&c->templ?c->templ->pattern:nullptr;
            const auto& known=streams_.policy[i];
            if(!p||!forwards_.contains(p)||p->key!=(i?TokenKind::KW_CLASS:TokenKind::KW_STRUCT)||
               (known.primary&&(p!=known.primary||c!=known.dependent)))return false;
            defaults[i]=c;
            policies[i]=p;
        }
        if(!stream_policy_defaults(t,cls,policies[0],policies[1],false)||
           !streams_.heads.emplace(cls,ForwardStreams::Head{}).second)return false;
        for(unsigned i=0;i<h->count-1;++i) {
            auto& known=streams_.policy[i];
            if(++known.defaults==1) {
                known.primary=policies[i];
                known.dependent=defaults[i];
                // The same canonical position may already have been
                // requested by the view partial or allocator definition.
                const bool earlier=i?alloc_.type==policies[i]:views_.primary&&units_.policy==policies[i];
                if(!earlier) {
                    known.first=invocation_name(h->defaults[i+1])->last().location;
                    if(!known.first||defaults[i]->templ->specialization_location!=known.first)return false;
                }
            }
        }
        return true;
    }
    unsigned stream_extra(const ClassEntity* c) const {
        if(c)for(const auto& p:streams_.policy) {
            if(c==p.dependent)return p.defaults+unsigned(c==cursors_.policy);
            for(unsigned i=0;i<2;++i)if(c==p.concrete[i])return p.substitutions[i];
        }
        return 0;
    }
    bool stream_substituted_first(const ClassEntity* c) const {
        if(c)for(const auto& p:streams_.policy)
            for(unsigned i=0;i<2;++i)if(c==p.concrete[i])return p.substituted_first[i];
        return false;
    }
    bool stream_forward_argument(const Type* t,const Type* unit,unsigned role,unsigned slot) {
        const auto* c=checked_type(t)&&!t->cv&&t->kind==TypeKind::Class?ClassOf(t):nullptr;
        const auto* f=c?c->templ:nullptr;
        auto& p=streams_.policy[role];
        if(!p.primary||!f||f->pattern!=p.primary||f->role!=TemplateRole::Specialization||
           c->owner!=p.primary->owner||c->name!=p.primary->name||!same_type(c->type,t)||
           f->dependent||f->primary_arguments||f->alias_stand_in||f->partial||
           f->explicit_instantiation||f->extern_instantiation||f->definition||f->definition_parameters||
           f->argument_count!=1||!f->arguments||f->arguments[0]!=unit||
           analyzer_.existing_unary_class_specialization(p.primary,unit)!=c)return false;
        if(f->explicit_specialization) {
            if(role||!c->complete||!c->scope||f->definition_state!=FactState::Done)return false;
        }else if(role&&!slot&&c->complete) {
            // A character allocator completed elsewhere is provisional.
            // It must also pass its own source and cache audit below.
            if(!c->scope||c->scope->entity!=c||f->definition_state!=FactState::Done||
               !p.primary->templ->definition)return false;
        }else if(c->complete||c->scope||c->layout!=FactState::NotStarted||f->definition_state!=FactState::NotStarted)
            return false;
        if(!p.concrete[slot]) {
            const bool earlier=forwards_.explicit_policy(c)||
                (!role&&p.primary==units_.policy&&units_.roles[slot].written)||
                (role&&(alloc_.concrete==c||text_owner_.allocator==c));
            // Substitution has no source token. A preceding explicit use,
            // by contrast, must retain its own checked first position.
            if((f->specialization_location!=0)!=earlier)return false;
            p.substituted_first[slot]=!earlier;
            p.concrete[slot]=c;
        }
        if(c!=p.concrete[slot])return false;
        ++p.substitutions[slot];
        return true;
    }
    bool stream_forward_alias(const AliasDecl& d,const Scope* home,const Name* n) {
        const auto* b=d.declared;
        const auto* c=checked_type(b->type)&&!b->type->cv&&b->type->kind==TypeKind::Class?ClassOf(b->type):nullptr;
        const auto* f=c?c->templ:nullptr;
        if(!f||!f->pattern||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !invoke_tag(f->pattern,home,n->last())||b->entity->name!=d.name||!b->ordinal)return false;
        const auto entry=streams_.heads.find(f->pattern);
        const auto slot=unit_argument(n->last());
        if(entry==streams_.heads.end()||slot<0||slot>1||entry->second.alias[slot]||
           f->role!=TemplateRole::Specialization||c->owner!=home||c->name!=f->pattern->name||
           !same_type(c->type,b->type)||c->complete||c->scope||c->layout!=FactState::NotStarted||
           f->specialization_location!=n->last().location||f->definition||f->definition_parameters||
           f->definition_state!=FactState::NotStarted||f->dependent||f->dependent_repeats||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           f->partial||f->alias_stand_in||f->primary_arguments||!f->arguments||
           f->argument_count!=f->pattern->templ->head->count)return false;
        const auto* unit=f->arguments[0];
        if(!checked_type(unit)||unit->cv||unit->kind!=TypeKind::Fundamental||
           unit->target!=target_model::Target::Linux||unit_slot(unit->fundamental)!=slot)return false;
        for(unsigned i=1;i<f->argument_count;++i)
            if(!stream_forward_argument(f->arguments[i],unit,i-1,slot))return false;
        entry->second.alias[slot]=c;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool stream_forward_key(const SpecializationKey& k,const ClassEntity* c) {
        auto found=streams_.heads.find(c->templ->pattern);
        if(found==streams_.heads.end()||!k.arguments)return false;
        if(c->templ->dependent)return cursor_stream_key(k,c);
        auto& head=found->second;
        const unsigned i=c==head.alias[0]?0:1;
        const auto* f=c->templ;
        const unsigned bit=k.count==1?1u:2u;
        if(head.alias[i]!=c||k.primary!=f->pattern||(head.keys[i]&bit)||
           (bit==2&&(k.count!=f->argument_count||k.arguments!=f->arguments))||
           k.arguments[0]!=f->arguments[0])return false;
        head.keys[i]|=bit;
        return true;
    }
    bool stream_forward_complete() {
        for(const auto& [c,head]:streams_.heads)
            if(!step(c->templ->head->ordinal)||head.keys[0]!=3||head.keys[1]!=3||
               bool(c->templ->definition)!=head.projection)return false;
        const auto& r=streams_.policy[0];
        if(!r.primary)return true;
        for(unsigned i=0;i<2;++i) {
            const auto* c=r.concrete[i];
            if(!c||r.substitutions[i]!=r.defaults)return false;
            // Only the independently audited character policy may
            // complete a previously opaque policy specialization.
            if(r.primary==units_.policy) {
                if(c!=units_.roles[i].derived)return false;
            }else if(c->complete||c->templ->explicit_specialization)return false;
            const auto& a=streams_.policy[1];
            if(a.substitutions[i]!=a.defaults)return false;
            const auto* concrete=a.concrete[i];
            if(concrete&&concrete->complete&&
               (i||a.primary!=alloc_.type||concrete!=alloc_.concrete||!alloc_.concrete_seen||
                !alloc_.requests||!alloc_.concrete_default))return false;
        }
        return r.primary!=units_.policy||!views_.primary||r.dependent==views_.dependent;
    }

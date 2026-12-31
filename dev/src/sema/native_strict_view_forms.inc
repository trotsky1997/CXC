// SPDX-License-Identifier: Apache-2.0
// A non-owning, two-field view in a closed, undemanded policy family.
// A short key produced by the declared default must have its full key
// and the precise additional character-policy formation. Neither key
// licenses completing the class, observing its layout or running a body.
    struct ViewForms {
        const ClassEntity* primary=nullptr;
        const ClassEntity* pattern=nullptr;
        const ClassEntity* dependent=nullptr;
        const TemplateParameterEntity* unit=nullptr;
        const Type* width=nullptr;
        const Identifier* width_name=nullptr;
        const Identifier* policy_name=nullptr;
        const Identifier* size_name=nullptr;
        const Identifier* ref_name=nullptr;
        const Identifier* limit=nullptr;
        const Identifier* no_match=nullptr;
        const Identifier* invalid=nullptr;
        const Binding* pointer=nullptr;
        const Binding* count=nullptr;
        const FunctionEntity* failure=nullptr;
        bool dependent_seen=false;
        uint32_t default_point=0;
        struct Entry {
            const Binding* alias=nullptr;
            const ClassEntity* instance=nullptr;
            unsigned keys=0;
        };
        Entry entries[5]{};
    } views_;
    bool view_family(const ClassEntity* c) const {
        return c&&views_.primary&&(c==views_.primary||c==views_.pattern||
                                  (c->templ&&c->templ->pattern==views_.primary));
    }
    bool view_policy(const Name* n,const Identifier* param) {
        return n&&!n->global&&!n->typename_keyword&&!n->dependent_qualifier&&n->components.size==1&&
            invoke_component(n->last(),1)&&invoke_tag(units_.policy,units_.policy->owner,n->last())&&
            selector_written_type_arg(n->last().arguments[0],param);
    }
    bool view_primary(const TemplateDecl& t,const Scope* scope,const ClassEntity* c) {
        const auto* f=c->templ;
        const auto* h=f->head;
        if(views_.primary||c->complete||c->scope||c->layout!=FactState::NotStarted||f->definition||
           f->pattern||f->role!=TemplateRole::Template||f->definition_parameters||f->dependent||f->partials||
           f->partial_positions!=2||!h||h->count!=2||h->trailing_pack!=2||!h->ordinal||!h->defaults||
           h->defaults[0]||!h->defaults[1]||!h->parameters||!h->parameters[0]||t.parameters->parameters.size!=2||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h))return false;
        const auto* p=h->parameters[0];
        const auto* q=h->parameters[1];
        const auto* param=t.parameters->parameters[1];
        const auto added=NativeStrictTemplateAudit::default_point(analyzer_,h,1);
        const auto* block=h->default_scopes?h->default_scopes[1]:nullptr;
        if(!added) {
            if(block!=p->owner)return false;
        }else {
            // The later default belongs to its own lexical parameter
            // scope. Bind both names at that declaration, not in the
            // outer namespace or the first forward declaration.
            if(!forwards_.earlier_view(c)||loan_.text!=c||!loan_.complete||!block||!q||
               block==p->owner||added<=h->ordinal||block->kind!=ScopeKind::TemplateParameters||
               !isolated_at(scope,added))return false;
            const auto* b=block->bindings;
            for(unsigned i=0;i<2;++i,b=b->next) {
                const auto* original=h->parameters[i];
                const auto* w=t.parameters->parameters[i];
                if(!w||!b||b->kind!=BindingKind::Type||b->declared_in!=block||b->name!=w->name||
                   b->hidden||b->invisible||!b->ordinal||b->ordinal>added||!b->entity||
                   b->entity->kind!=EntityKind::TemplateParameter||!same_type(b->type,original->type))return false;
                const auto* local=static_cast<const TemplateParameterEntity*>(b->entity);
                if(local->owner!=block||local->name!=w->name||local->canonical!=original->canonical||
                   local->template_template||local->non_type||local->pack||local->depth||local->index!=i)return false;
                (i?q:p)=local;
            }
            // The lexical list ends in the original class binding,
            // reintroduced at the later declaration. Its ordinal is
            // still the first point, not this default's definition.
            if(!b||b->next||b->entity!=c||b->kind!=BindingKind::Type||b->name!=c->name||
               b->introduced_by_using||b->invisible||b->hidden||b->ordinal<=h->ordinal||
               b->ordinal>=added||!same_type(b->type,c->type))return false;
        }
        const auto* n=invocation_name(h->defaults[1]);
        if(!block||block->parent!=scope||block->directives||!param||!q||q->owner!=block||!q->name||
           !selector_type_head(t.parameters->parameters[0],p,block,0,false,nullptr,
                               h->default_values?h->default_values[0]:nullptr)||
           param->default_type!=h->defaults[1]||!view_policy(n,p->name)||p->name==units_.policy->name)return false;
        // Check the parameter identity independently of its policy default.
        if(param->kind!=TemplateParameterKind::Type||param->pack||param->default_value||param->name!=q->name||
           q->non_type||q->template_template||q->pack||q->index!=1||!q->canonical||
           !checked_type(q->type)||q->type->cv||q->type->kind!=TypeKind::TemplateParameter||
           (h->default_values&&h->default_values[1]))return false;
        const auto* slot=graph_.names.find(block,q->name);
        if(!slot||!slot->type||slot->type->declared_in!=block||slot->type->entity!=q||
           !same_type(slot->type->type,q->type))return false;
        views_.primary=c;
        views_.default_point=n->last().location;
        return true;
    }
    bool view_template(const TemplateDecl& t,const Scope* owner) {
        if(!units_.family||views_.pattern||owner!=units_.policy->owner||t.kind!=DeclKind::Template||
           !t.parameters||!t.declaration||t.declaration->kind!=DeclKind::Class||TemplateConstraint(t))return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        const auto* n=w?w->name:spec.kind==DeclSpecKind::Elaborated?spec.name:nullptr;
        if(!n||n->global||n->dependent_qualifier||n->typename_keyword||n->components.size!=1||
           !invoke_component(n->last(),w?2:0))return false;
        const auto* e=graph_.names.find(owner,n->last().identifier);
        const auto* tag=e?e->tag:nullptr;
        if(!tag||e->type!=tag||e->value||!tag->entity||tag->entity->kind!=EntityKind::Class||
           tag->hidden||tag->invisible||!isolated_at(owner,tag->ordinal)||!binding_identity(tag))return false;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        const auto* f=c->templ;
        if(!f||!invoke_tag(c,owner,n->last())||c->key!=TokenKind::KW_CLASS||f->partial||f->alias_stand_in||
           f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization)return false;
        if(!w)return spec.keyword==TokenKind::KW_CLASS&&view_primary(t,owner,c);
        const auto* partial=selector_definition(w,t.location);
        const auto* g=partial?partial->templ:nullptr;
        if(views_.primary!=c||w->key!=c->key||w->storage||w->has_base_clause||w->attributes||w->pack||
           w->final||!w->bases.empty()||w->members.size!=(edition_>20?83u:80u)||!g||
           g->pattern!=c||g->role!=TemplateRole::Partial||g->definition!=w||g->partials||g->next_partial||
           g->partial||g->alias_stand_in||g->explicit_specialization||g->explicit_instantiation||g->extern_instantiation||
           !g->dependent||g->argument_count!=2||!g->arguments||
           !probe_head(t,g->head,g->definition_parameters,owner)||partial->owner!=owner||partial->key!=c->key||
           partial->name!=c->name||!partial->scope||partial->scope->entity!=partial||partial->scope->directives||
           partial->scope->parent!=g->definition_parameters||!partial->complete||partial->empty||partial->anonymous||
           partial->dynamic||partial->polymorphic||partial->alignment_request||partial->pack||partial->packed||
           partial->may_alias||partial->layout!=FactState::NotStarted||partial->members==nullptr||
           partial->member_count!=2||!partial->members_initialized||!partial->user_declared_constructor||
           partial->has_conversion_functions||partial->bases||partial->base_count||!checked_type(partial->type)||
           partial->type->kind!=TypeKind::Class||partial->type->entity!=partial)return false;
        const auto* p=g->head->parameters[0];
        const auto& a=n->last().arguments[1];
        if(!p->name||!selector_written_type_arg(n->last().arguments[0],p->name)||a.expression||a.pack||
           !view_policy(invocation_name(a.type),p->name)||!same_type(g->arguments[0],p->type)||
           !checked_type(g->arguments[1])||g->arguments[1]->kind!=TypeKind::Class||g->arguments[1]->cv)return false;
        const auto* policy=ClassOf(g->arguments[1]);
        if(!policy||!policy->templ||policy->templ->pattern!=units_.policy)return false;
        views_.unit=p;
        views_.pattern=partial;
        views_.dependent=policy;
        return view_members(*w);
    }
    bool view_alias(const AliasDecl& d,const Scope* scope) {
        if(!views_.pattern||scope!=views_.primary->owner||d.attributes||!d.name)return false;
        const auto* b=d.declared;
        const auto* n=invocation_name(d.type);
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !invoke_tag(views_.primary,scope,n->last())||!b||b->kind!=BindingKind::TypeAlias||b->dependent||
           b->declared_in!=scope||b->name!=d.name||b->aligned_alias||!b->entity||!binding_identity(b)||
           b->hidden||b->invisible||b->introduced_by_using||b->entity->kind!=EntityKind::Typedef||
           b->entity->owner!=scope||!isolated_at(scope,b->ordinal)||!b->type||b->type->cv||
           b->type->kind!=TypeKind::Class)return false;
        const int slot=unit_argument(n->last());
        const auto* cls=ClassOf(b->type);
        const auto* f=cls?cls->templ:nullptr;
        if(slot<0||views_.entries[slot].instance||!view_family(cls)||!f||f->pattern!=views_.primary||
           f->specialization_location!=n->last().location||f->argument_count!=2||!f->arguments||
           !same_type(cls->type,b->type)||!checked_type(f->arguments[0])||f->arguments[0]->cv||
           f->arguments[0]->kind!=TypeKind::Fundamental||unit_slot(f->arguments[0]->fundamental)!=slot||
           !checked_type(f->arguments[1])||f->arguments[1]->cv||f->arguments[1]->kind!=TypeKind::Class)return false;
        views_.entries[slot].instance=cls;
        views_.entries[slot].alias=b;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool view_instance(const SpecializationKey& key,const Entity* e,bool opaque_source) {
        if(!string_parse_key(key,e)||!writer_instance(key,e)||!decimal_instance(key,e)||!expansion_instance(key,e)||
           !rounding_instance(key,e)||!binary_instance(key,e))return false;
        if(wide_string_view(e))return true;
        if(!views_.primary||(key.primary!=views_.primary&&e!=views_.dependent))return unit_instance(key,e,opaque_source);
        // loan_formation has consumed the exact two-argument key
        // and its request count. Do not also charge the view partial.
        if(opaque_source)return loan_.complete&&loan_.text==views_.primary&&key.primary==loan_.text&&e!=views_.dependent;
        if(!e||e->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(e);
        const auto* f=c->templ;
        if(!f||f->role!=TemplateRole::Specialization||f->pattern!=key.primary||f->definition||
           f->definition_parameters||!f->arguments||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->alias_stand_in||f->partials||!key.arguments)return false;
        if(c!=view_complete_&&(c->scope||c->complete||c->layout!=FactState::NotStarted||
           f->partial||f->definition_state!=FactState::NotStarted))return false;
        if(c==views_.dependent) {
            if(key.primary!=units_.policy||key.count!=1||f->argument_count!=1||key.arguments!=f->arguments||
               !f->dependent||f->dependent_repeats!=2u+unsigned(bool(text_owner_.primary))+stream_extra(c)+wide_string_requests(c)||!f->primary_arguments||views_.dependent_seen||
               f->specialization_location!=(c==streams_.policy[0].dependent&&streams_.policy[0].first?
                    streams_.policy[0].first:views_.default_point)||!same_type(key.arguments[0],views_.unit->type))
                return false;
            views_.dependent_seen=true;
            return true;
        }
        if(f->dependent||f->dependent_repeats||f->primary_arguments||f->argument_count!=2||
           (key.count!=1&&key.count!=2)||!key.arguments[0]||key.arguments[0]!=f->arguments[0]||
           (key.count==2&&key.arguments!=f->arguments)||key.arguments[0]->kind!=TypeKind::Fundamental)
            return false;
        const auto slot=unit_slot(key.arguments[0]->fundamental);
        if(slot<0||views_.entries[slot].instance!=c||(views_.entries[slot].keys&key.count))return false;
        views_.entries[slot].keys|=key.count;
        return true;
    }
    // The dependent policy names also need corresponding byte services
    // in the narrow specialization. Check the actual inherited bindings.
    bool view_policy_base() {
        const auto* base=static_cast<const ClassEntity*>(units_.narrow->bases->base);
        const auto* member=graph_.names.find(base->scope,units_.family->scope->bindings->name);
        const auto* alias=member?member->type:nullptr;
        if(!alias||alias->kind!=BindingKind::TypeAlias||alias->access!=Access::Public||alias->introduced_by_using||
           alias->declared_in!=base->scope||!same_type(alias->type,units_.narrow->templ->arguments[0]))return false;
        for(unsigned i=0;i<3;++i) {
            const auto* name=units_.methods[i==2?3:i]->name;
            const auto* e=graph_.names.find(base->scope,name);
            const auto* method=e?function(e->value):nullptr;
            if(!method||!deferred_byte_operations_.contains(method)||method->owner!=base->scope||
               !method->is_constexpr||!method->is_static||!query_lookup(base->scope,method,false))return false;
            const auto* t=method->type;
            const auto* ch=alias->type;
            if(i<2) {
                if(t->param_count!=2||!same_type(t->params[0],ch)||!same_type(t->params[1],ch)||
                   t->element->kind!=TypeKind::Fundamental||t->element->fundamental!=FundamentalType::Bool||
                   t->element->cv)return false;
            }else if(t->param_count!=3||!unit_pointer(t->params[0],ch)||!same_type(t->params[0],t->element)||
                     !same_type(t->params[1],views_.width)||t->params[2]->kind!=TypeKind::LValueReference||
                     !same_type(t->params[2]->element,t->element->element))return false;
        }
        return true;
    }
    bool view_finish() {
        if(!formatter_complete()||!emission_complete()||writer_instances_.size()+emit_instances_.size()!=writer_keys_.size())return false;
        if(!views_.primary)return true;
        if(!views_.pattern||!views_.dependent_seen||!view_policy_base())return false;
        for(unsigned i=0;i<5;++i) {
            const auto& entry=views_.entries[i];
            if(i==4&&edition_<20&&!entry.instance)break;
            if(entry.keys!=3||!entry.instance||!units_.roles[i].derived||
               !same_type(entry.instance->templ->arguments[1],units_.roles[i].derived->type))return false;
        }
        return true;
    }
#include "sema/native_strict_view_members.inc"

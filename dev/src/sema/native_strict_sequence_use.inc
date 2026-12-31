// SPDX-License-Identifier: Apache-2.0
// Resolve a sequence consumer where it is written. The role of its
// provider is fixed by sequence_declaration, never by its spelling.
    bool sequence_index_type(const Name* n,const Scope* lexical,const Scope* owner,unsigned limit,
                             const Type* t,IndexKind indices) {
        if(indices==IndexKind::Enclosed) {
            if(!owner||owner->parent!=sequence_.owner)return false;
            owner=sequence_.owner;
            indices=IndexKind::Sequence;
        }
        if(!plain_name(n)||!wide_unsigned(t)||t->cv||
           (indices==IndexKind::Sequence&&!same_type(t,sequence_.size)))return false;
        if(!n->qualified())return sequence_size(n,t,lexical,owner);
        const auto* target=indices==IndexKind::Sequence?sequence_.owner:
            direct_child_namespace(graph_.global,n->components[0]);
        if(!element_namespace(lexical,n,target,1,1,limit)||!isolated_at(target,limit))return false;
        const auto* e=graph_.names.find(target,n->last().identifier);
        const auto* b=e?e->type:nullptr;
        if(b&&b->introduced_by_using) {
            const auto* source=graph_.names.find(graph_.global,n->last().identifier);
            if(!source||!source->type||source->type->introduced_by_using||source->type->entity!=b->entity||
               source->type->kind!=BindingKind::TypeAlias||!same_type(source->type->type,t))return false;
        }
        return b&&!e->value&&b->kind==BindingKind::TypeAlias&&
            b->declared_in==target&&b->ordinal&&b->ordinal<=limit&&same_type(b->type,t);
    }
    const AliasTemplateEntity* sequence_provider(const AliasDecl& d,const Scope* owner,const Scope* lexical,
                                                  const Name* n,bool dependent) {
        const auto* b=d.declared;
        if(!owner||owner->kind!=ScopeKind::Namespace||!n||n->global||n->typename_keyword||
           n->dependent_qualifier||n->components.empty()||!d.name||d.attributes||!b||b->name!=d.name||
           b->declared_in!=owner||b->introduced_by_using||b->aligned_alias||b->kind!=BindingKind::TypeAlias||
           !b->ordinal||!b->entity||b->entity->owner!=owner||!same_type(b->entity->type,b->type)||
           b->entity->kind!=(dependent?EntityKind::AliasTemplate:EntityKind::Typedef)||
           !isolated_at(owner,b->ordinal)||!isolated_at(sequence_.owner,b->ordinal))return nullptr;
        const auto* e=graph_.names.find(owner,d.name);
        if(!e||e->type!=b||e->value||e->tag)return nullptr;
        const auto& part=n->last();
        if(n->components.size==1) {
            if(owner!=sequence_.owner||!element_lookup(lexical,owner,part.identifier,n->location,b->ordinal))return nullptr;
        }else if(!element_namespace(lexical,n,sequence_.owner,1,1,b->ordinal))return nullptr;
        const auto* entry=graph_.names.find(sequence_.owner,part.identifier);
        const auto* target=entry?entry->type:nullptr;
        if(!target||entry->value||entry->tag||target->kind!=BindingKind::TypeAlias||target->introduced_by_using||
           target->declared_in!=sequence_.owner||!target->ordinal||target->ordinal>=b->ordinal)return nullptr;
        for(const auto* provider:{sequence_.index,sequence_.count,sequence_.pack,sequence_.make})
            if(provider&&target->entity==provider&&sequence_id(part,provider,part.arguments.size))return provider;
        return nullptr;
    }
    bool sequence_consume(const AliasTemplateEntity* alias) {
        auto it=sequence_.requests.find(alias);
        if(it==sequence_.requests.end()||it->second>=UINT8_MAX-1)return false;
        ++it->second;++out_.lookup_identity_checks;
        return true;
    }
    // Check forwarding against actual typed parameter identity, even for a
    // canonical cache hit. A second layer of unobserved uses is forbidden.
    bool sequence_projection(const TemplateDecl& td,const Scope* owner,const AliasDecl& d) {
        const auto* b=d.declared;
        if(!b||!b->entity||b->entity->kind!=EntityKind::AliasTemplate)return false;
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        const auto* h=alias->head;
        if(!h||!h->parameters||!h->count||h->count!=td.parameters->parameters.size||!h->parameters[0]||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h))return false;
        const auto* p=h->parameters;
        const auto* scope=p[0]->owner;
        const auto* n=transform_name(d.type);
        const auto* provider=sequence_provider(d,owner,scope,n,true);
        if(!provider||!scope||scope->kind!=ScopeKind::TemplateParameters||scope->parent!=owner||scope->directives)return false;
        const auto& args=n->last().arguments;
        if(args.size!=(provider==sequence_.make?2u:1u))return false;
        if(provider==sequence_.index) {
            unsigned types=0;
            while(types<h->count&&p[types]&&!p[types]->non_type)++types;
            if(types>=h->count||types+2<h->count||
               !sequence_head(td,h,owner,types,types+2==h->count,false,true,IndexKind::Sequence))return false;
            const auto* pack=p[h->count-1];
            const auto* type=b->type;
            if(!sequence_value(args[0],pack->name,true)||type->kind!=TypeKind::Class||type->cv)return false;
            const auto* c=ClassOf(type);
            const auto* f=c?c->templ:nullptr;
            if(!f||f->pattern!=sequence_.list||!f->dependent||f->argument_count!=2||!f->arguments||
               !same_type(f->arguments[0],sequence_.size)||!sequence_pack(f->arguments[1],1,pack)||
               !same_type(NativeStrictTemplateAudit::existing_alias(analyzer_,provider,f->arguments[1]),type))return false;
            if(h->count==1) {
                if(!same_type(provider->type,type))return false;
            }else if(!sequence_.expected.contains(c)&&!sequence_form(type,sequence_.list,0))return false;
        }else {
            if(!same_type(provider->type,b->type))return false;
            if(provider==sequence_.pack) {
                if(h->count!=1||h->trailing_pack||!shape_named_pack(td,h,scope,0)||
                   !shape_forward_arg(args[0],p[0]))
                    return false;
            }else {
                const bool first_type=provider==sequence_.make;
                if(!sequence_head(td,h,owner,first_type,true,false,false,
                                  first_type?IndexKind::Declared:IndexKind::Sequence)||
                   (first_type&&!selector_written_type_arg(args[0],p[0]->name))||
                   !sequence_value(args[first_type],p[first_type]->name))return false;
            }
        }
        return sequence_.requests.emplace(alias,0).second&&sequence_consume(provider);
    }
    static bool sequence_literal(const TemplateArgument& argument,unsigned& number) {
        const auto* e=argument.expression;
        if(argument.pack||argument.type||!e||e->kind!=ExprKind::Literal)return false;
        const auto& literal=static_cast<const LiteralExpr&>(*e);
        const auto text=literal.spelling;
        if(literal.floating||literal.imaginary||literal.bit_int||literal.has_string_value||!text.text||
           !text.length||text.length>3||(text.length>1&&text.text[0]=='0'))return false;
        number=0;
        for(unsigned i=0;i<text.length;++i) {
            const auto ch=text.text[i];
            if(ch<'0'||ch>'9')return false;
            number=number*10+unsigned(ch-'0');
        }
        return number<=128;
    }
    bool bounded_index(const Type* t,const Type* index) {
        return checked_type(t)&&t->kind==TypeKind::Value&&!t->cv&&!t->entity&&
            same_type(t->element,index)&&t->bound<=128;
    }
    bool sequence_number(const Type* t) {return bounded_index(t,sequence_.size);}
    bool sequence_result(const ClassEntity* c,const ClassTemplateFacts* f) {
        return f&&f->pattern==sequence_.list&&f->role==TemplateRole::Specialization&&!f->dependent&&
            !f->primary_arguments&&f->argument_count==2&&f->arguments&&same_type(f->arguments[0],sequence_.size)&&
            !f->definition&&!f->partial&&!f->definition_parameters&&f->definition_state==FactState::NotStarted&&
            !f->alias_stand_in&&!f->explicit_specialization&&!f->explicit_instantiation&&!f->extern_instantiation&&
            !c->complete&&!c->scope&&!c->members&&c->layout==FactState::NotStarted&&
            c->name==sequence_.list->name&&c->owner==sequence_.owner;
    }
    // The list itself must remain a type. For a generated list also prove
    // the complete chain of N+1 specializations from N to zero and the
    // valid-bound dispatch. Do not instantiate anything while checking it.
    bool sequence_concrete_alias(const AliasDecl& d,const Scope* owner) {
        if(sequence_.phase!=Sequence::Complete||summaries_||unexpected_enrolled_||expected_provider_witness_||
           allocation_role_||analyzer_.c_source())return false;
        const auto* n=transform_name(d.type);
        const auto* provider=sequence_provider(d,owner,owner,n,false);
        if(!provider||(provider!=sequence_.index&&provider!=sequence_.count)||!binding_identity(d.declared))return false;
        const bool generated=provider==sequence_.count;
        const auto& args=n->last().arguments;
        unsigned size=args.size;
        if(generated&&(size!=1||!sequence_literal(args[0],size)))return false;
        const auto* t=d.declared->type;
        if(size>128||t->kind!=TypeKind::Class||t->cv)return false;
        const auto* c=ClassOf(t);
        const auto* f=c?c->templ:nullptr;
        if(!sequence_result(c,f)||!same_type(t,c->type))return false;
        const auto* pack=f->arguments[1];
        if(!checked_type(pack)||pack->kind!=TypeKind::Pack||pack->param_count!=size||(size&&!pack->params))return false;
        for(unsigned i=0;i<size;++i) {
            unsigned value=i;
            if(!step(d.location)||(!generated&&!sequence_literal(args[i],value))||
               !sequence_number(pack->params[i])||pack->params[i]->bound!=value)return false;
        }
        if(!generated&&!same_type(NativeStrictTemplateAudit::existing_alias(analyzer_,provider,pack),t))return false;
        auto& routes=sequence_.produced[c];
        if(!routes&&(f->specialization_location!=(generated?sequence_.last_loc:0)||
                     !sequence_.expected.emplace(c,1u).second))return false;
        if(generated&&!(routes&2u)) {
            // Substitution of the empty pack produces both the one-argument
            // request and its canonical two-argument key.
            if(!size)sequence_.expected.at(c)|=2u;
            for(unsigned i=0;i<=size;++i)
                if(!step(d.location)||!sequence_.stages.emplace(size*130+i,Sequence::Stage{c,nullptr,i==size?3u:1u}).second)
                    return false;
            if(!sequence_.stages.emplace(size*130+129,Sequence::Stage{c,nullptr,1}).second)return false;
        }
        routes|=generated?2u:1u;
        return sequence_consume(provider);
    }
    bool sequence_stage(const SpecializationKey& key,const ClassEntity* c) {
        const auto* f=c->templ;
        const bool bound=key.primary==sequence_.bound;
        if(!f||f->pattern!=key.primary||(!bound&&key.primary!=sequence_.generator)||f->dependent||
           f->role!=TemplateRole::Specialization||f->primary_arguments||f->alias_stand_in||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->definition||f->definition_parameters||
           f->definition_state!=FactState::Done||f->dependent_repeats||c->layout!=FactState::NotStarted||
           !c->complete||c->members||!c->scope||c->scope->entity!=c||c->scope->directives||
           c->name!=f->pattern->name||c->owner!=f->pattern->owner||
           !f->arguments||f->argument_count!=(bound?3u:4u)||(key.count!=3&&key.count!=f->argument_count))return false;
        for(unsigned i=0;i<key.count;++i)if(!same_type(key.arguments[i],f->arguments[i]))return false;
        const auto* a=f->arguments;
        if(!same_type(a[0],sequence_.size)||!sequence_number(a[1]))return false;
        const auto left=unsigned(a[1]->bound);
        const auto* bit=a[2];
        if(!checked_type(bit)||bit->kind!=TypeKind::Value||bit->cv||bit->entity||bit->bound!=unsigned(bound||!left)||
           !scalar(bit->element)||bit->element->fundamental!=FundamentalType::Bool||
           f->partial!=(bound?sequence_.valid:left?sequence_.step:sequence_.last))return false;
        unsigned size=left;
        if(!bound) {
            const auto* pack=a[3];
            if(!checked_type(pack)||pack->kind!=TypeKind::Pack||pack->param_count>128-left||
               (pack->param_count&&!pack->params))return false;
            for(unsigned i=0;i<pack->param_count;++i)
                if(!step(f->specialization_location)||!sequence_number(pack->params[i])||pack->params[i]->bound!=left+i)
                    return false;
            size+=pack->param_count;
        }
        if(f->specialization_location!=(bound?0:left==size?sequence_.root_loc:sequence_.step_loc))return false;
        const auto it=sequence_.stages.find(size*130+(bound?129:left));
        if(it==sequence_.stages.end())return false;
        auto& stage=it->second;
        const auto kind=key.count==f->argument_count?1u:2u;
        if(!(stage.outstanding&kind)||(stage.instance&&stage.instance!=c))return false;
        const auto* e=graph_.names.find(c->scope,sequence_.result);
        const auto* b=e?e->type:nullptr;
        if(!iterator_alias_binding(c,b,sequence_.result)||!same_type(b->type,stage.result->type)||
           (bound&&!same_type(NativeStrictTemplateAudit::existing_alias(analyzer_,sequence_.count,a[1]),b->type)))return false;
        stage.instance=c;
        stage.outstanding&=~kind;
        if(!stage.outstanding)sequence_.stages.erase(it);
        return true;
    }

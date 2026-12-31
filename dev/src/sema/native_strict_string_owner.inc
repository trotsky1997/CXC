// SPDX-License-Identifier: Apache-2.0
// Non-emission dependencies of number conversion helpers. These identities
// are published only by validation of the owning class and its backing
// storage, never by matching an overload name in a caller.
    struct StringOwner {
        const ClassEntity *primary=nullptr,*narrow=nullptr,*store=nullptr;
        const ClassEntity *forward=nullptr,*dependent_allocator=nullptr;
        const ClassEntity *abi_type=nullptr,*policy=nullptr,*allocator=nullptr;
        uint32_t first=0;
        const Binding *alias=nullptr,*abi=nullptr;
        unsigned keys=0;
        const VariableEntity* storage=nullptr;
        const FunctionEntity* heap_init=nullptr;
        const FunctionEntity *init=nullptr,*counted=nullptr,*move=nullptr,*data=nullptr;
        const FunctionEntity *assign=nullptr,*assign_from=nullptr,*append=nullptr,*length=nullptr;
        ViewSet members;
        std::array<const FunctionEntity*,StringPlan::Count> services{};
        std::unordered_set<const Expr*> expressions;
        unsigned edges=0,incoming=0;
        bool verified=false,closed=false;
        ViewSet roots;
        std::array<const FunctionEntity*,145> methods{};
        std::array<const VariableEntity*,2> limits{};
        const ClassSpecifier* written=nullptr;
        uint32_t point=0;
    } text_owner_;
    bool string_fp_dependencies(const FunctionEntity* counted,const FunctionEntity* data,
                                const FunctionEntity* move) const {
        const auto& s=text_owner_;
        return s.narrow&&counted&&counted==s.counted&&data&&data==s.data&&move&&move==s.move&&
            s.members.contains(counted)&&s.members.contains(data)&&s.members.contains(move);
    }
    bool string_access_dependencies(const VariableEntity* storage,const FunctionEntity* init,
                                   const FunctionEntity* assign,const FunctionEntity* assign_from,
                                   const FunctionEntity* append,const FunctionEntity* fail,
                                   const FunctionEntity* length) const {
        const auto& s=text_owner_;
        return s.narrow&&s.store&&storage&&storage==s.storage&&init&&init==s.init&&s.members.contains(init)&&
            assign&&assign==s.assign&&assign_from&&assign_from==s.assign_from&&append&&append==s.append&&
            inline_owners_.contains(s.store)&&inline_closure_.contains(assign)&&inline_closure_.contains(assign_from)&&
            inline_closure_.contains(append)&&length&&length==s.length&&deferred_byte_operations_.contains(length)&&
            fail&&fail==throw_.helper;
    }
    // The ABI forward has no defaults. The owning header supplies both
    // defaults in one declaration. Match their ordinals separately from
    // the first declaration when the ABI header appears first.
    bool string_forward(const TemplateDecl& t,const ClassEntity* c,const TemplateHead* h,bool earlier) {
        if(text_owner_.forward||!h->parameters||!h->ordinal||h->trailing_pack!=3||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h)||!h->parameters[0]||
           !isolated_at(c->owner,h->ordinal))return false;
        for(unsigned i=0;i<3;++i) {
            const auto* w=t.parameters->parameters[i];
            const auto* p=h->parameters[i];
            if(!step(t.location)||!w||!w->name||w->kind!=TemplateParameterKind::Type||w->pack||
               w->default_type||w->default_value||w->parameters||w->declarator||!w->specifiers.empty()||
               !p||p->template_template||p->non_type||p->pack||p->index!=i||p->depth||!p->canonical||
               !same_type(p->type,p->canonical->type)||p->owner!=h->parameters[0]->owner||
               (earlier&&!selector_type_head(w,p,p->owner,i,false,nullptr,nullptr)))return false;
        }
        text_owner_.forward=c;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool string_template(const TemplateDecl& t,const Scope* owner) {
        using K=TokenKind;
        if(!tag_mode(owner)||t.kind!=DeclKind::Template||!t.parameters||!t.declaration||
           t.declaration->kind!=DeclKind::Class||TemplateConstraint(t))return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        if(spec.kind==DeclSpecKind::Class&&t.parameters->parameters.empty())
            return string_definition(t,owner,spec.class_specifier);
        if(spec.kind!=DeclSpecKind::Elaborated||spec.keyword!=K::KW_CLASS||!plain_name(spec.name)||
           spec.name->qualified()||spec.name->typename_keyword||t.parameters->parameters.size!=3)return false;
        const auto* c=alloc_tag(owner,spec.name->last().identifier);
        const auto* f=c?c->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        if(!h||h->count!=3||!h->defaults||!h->defaults[1]||!h->defaults[2]||h->defaults[0]||
           c->key!=K::KW_CLASS||c->complete||c->scope||c->anonymous||c->layout!=FactState::NotStarted||
           f->role!=TemplateRole::Template||f->pattern||f->partial||f->partials||f->arguments||f->argument_count||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           f->definition||f->definition_parameters||f->alias_stand_in||!checked_type(c->type)||c->type->cv||
           c->type->target!=target_model::Target::Linux||ClassOf(c->type)!=c||
           (f->partial_positions&&f->partial_positions!=2))return false;
        const bool later=NativeStrictTemplateAudit::default_point(analyzer_,h,1)!=0;
        if(!t.parameters->parameters[1]||!t.parameters->parameters[1]->default_type)
            return (later?!text_owner_.primary:text_owner_.primary==c)&&string_forward(t,c,h,later);
        if(text_owner_.primary||text_owner_.forward!=(later?c:nullptr)||!views_.dependent||
           alloc_.next!=DormantAllocator::Done||!strings_.tail||!units_.narrow||
           !stream_policy_defaults(t,c,units_.policy,alloc_.type,later)||
           NativeStrictTemplateAudit::default_class(analyzer_,h,1)!=views_.dependent)return false;
        const auto* a=NativeStrictTemplateAudit::default_class(analyzer_,h,2);
        if(!a||!alloc_form(a->type,h->parameters[0]->type,alloc_.type))return false;
        text_owner_.primary=c;
        text_owner_.dependent_allocator=a;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool string_finish() {
        const auto& s=text_owner_;
        if(!s.primary)return !s.forward;
        if(s.narrow) {
            if(!s.alias||!s.abi||s.abi_type!=s.narrow||s.primary!=s.forward||s.keys!=3||
               !wide_owner_.pattern||!wide_owner_.checked||!string_operators_.finished||!parsing_.finished||
               !strings_.finished||!string_fp_.audited||!string_heap()||!string_incoming()||
               !string_layout_finish())return false;
            auto& absent=out_.dormant_string_functions;
            for(const auto* f:s.methods)if(f)absent.push_back(f);
            for(const auto* f:string_operators_.roots)absent.push_back(f);
            for(const auto* f:string_operators_.patterns)absent.push_back(f);
            absent.push_back(s.narrow->destructor);
            absent.push_back(s.heap_init);
            absent.push_back(parsing_.invalid);
            absent.push_back(parsing_.range);
            for(const auto* v:s.limits)out_.dormant_string_limits.push_back(v);
            out_.dormant_string_edges=s.edges;
            out_.dormant_string_incoming=s.incoming;
            out_.dormant_string_roots=s.roots.size();
            text_owner_.closed=true;
            return true;
        }
        if(s.primary->templ->partial_positions||s.alias)return false;
        return (!s.abi&&!s.forward&&!s.keys)||(s.abi&&s.forward==s.primary&&s.keys==2);
    }
    bool string_class(const ClassEntity* c) const {
        const auto& s=text_owner_;
        return c&&s.primary&&(c==s.primary||c==s.narrow||c==s.abi_type||
            (c->templ&&c->templ->pattern==s.primary));
    }
    bool string_char_argument(const TemplateArgument& a,const Type* t) {
        return t&&t->kind==TypeKind::Fundamental&&t->fundamental==FundamentalType::Char&&!t->cv&&
            t->target==target_model::Target::Linux&&!a.expression&&!a.pack&&a.type&&a.type->specifiers.size==1&&
            selector_empty_declarator(a.type->declarator)&&search_word(a.type->specifiers[0],TokenKind::KW_CHAR);
    }
    bool string_policy_arguments(const NameComponent& part,const ClassEntity* c) {
        auto& s=text_owner_;
        const auto* t=c->templ;
        if(!invoke_component(part,3)||!t||!t->arguments||t->argument_count!=3||
           !string_char_argument(part.arguments[0],t->arguments[0]))return false;
        const ClassEntity* parts[2]{};
        for(unsigned i=1;i<3;++i) {
            const auto& raw=part.arguments[i];
            const auto* a=t->arguments[i];
            const auto* cls=a?ClassOf(a):nullptr;
            const auto* f=cls?cls->templ:nullptr;
            const auto* id=raw.type?invocation_name(raw.type):nullptr;
            if(raw.pack||raw.expression||!id||id->global||id->typename_keyword||id->dependent_qualifier||
               id->components.size!=1||unit_argument(id->last())!=0||!f||!f->pattern||
               !invoke_tag(f->pattern,c->owner,id->last())||!same_type(a,cls->type)||
               f->role!=TemplateRole::Specialization||f->argument_count!=1||!f->arguments||
               !same_type(f->arguments[0],t->arguments[0])||f->partial||f->dependent||f->alias_stand_in||
               f->explicit_instantiation||f->extern_instantiation||cls->owner!=c->owner||
               cls->key!=(i==1?TokenKind::KW_STRUCT:TokenKind::KW_CLASS)||
               analyzer_.existing_unary_class_specialization(f->pattern,t->arguments[0])!=cls)return false;
            if(!s.allocator&&i==2&&f->specialization_location!=id->last().location&&
               !stream_substituted_first(cls))return false;
            parts[i-1]=cls;
        }
        if((s.policy&&s.policy!=parts[0])||(s.allocator&&s.allocator!=parts[1]))return false;
        s.policy=parts[0];s.allocator=parts[1];
        return true;
    }
    bool string_alias(const AliasDecl& d,const Scope* home) {
        auto& s=text_owner_;
        const auto* p=s.primary?s.primary:s.forward;
        const auto* b=d.declared;
        if(!p||home!=p->owner||d.attributes||!d.name||!d.type||!b||!b->entity||
           b->kind!=BindingKind::TypeAlias||b->name!=d.name||b->declared_in!=home||b->hidden||b->invisible||
           b->introduced_by_using||b->aligned_alias||b->dependent||!binding_identity(b)||!checked_type(b->type)||
           b->entity->kind!=EntityKind::Typedef||b->entity->name!=d.name||b->entity->owner!=home||
           !same_type(b->entity->type,b->type)||!isolated_at(home,b->ordinal))return false;
        const auto* c=ClassOf(b->type);
        const auto* f=c?c->templ:nullptr;
        const auto* n=invocation_name(d.type);
        const auto* e=graph_.names.find(home,b->name);
        if(!f||!e||!e->type||e->type->entity!=b->entity||e->tag||e->value||e->functions||
           !same_type(b->type,c->type)||f->role!=TemplateRole::Specialization||f->pattern!=p||
           !n||n->components.size!=1||n->global||n->typename_keyword||n->dependent_qualifier||
           !invoke_tag(p,home,n->last())||f->dependent||f->explicit_instantiation||f->extern_instantiation||
           f->partial||f->alias_stand_in||!f->arguments||f->argument_count!=3)return false;
        const auto& part=n->last();
        const auto* prior=s.alias?s.alias:s.abi;
        if(prior&&(prior->entity!=b->entity||prior->ordinal!=b->ordinal||prior->name!=b->name||
                   !same_type(prior->type,b->type)))return false;
        if(part.arguments.size==3) {
            if(!s.forward||s.abi||!string_policy_arguments(part,c)||
               !forwards_.owner_alias(d,home,f->arguments[1],s.policy))return false;
            if(!s.first)s.first=part.location;
            s.abi=b;s.abi_type=c;
        }else {
            if(!s.narrow||c!=s.narrow||s.alias||unit_argument(part)!=0)return false;
            s.alias=b;
        }
        ++out_.sdk_inert_type_alias_checks;
        return true;
    }
    bool string_parse_dependencies(const FunctionEntity* c_str,const FunctionEntity* invalid,
                                   const FunctionEntity* range) const {
        const auto& s=text_owner_;
        return s.narrow&&s.abi&&s.alias&&c_str&&c_str==s.methods[43]&&s.members.contains(c_str)&&
            interfaces_.parse_targets(invalid,range,s.narrow->owner)&&string_parse_calls(c_str)==8&&
            string_parse_calls(invalid)==8&&string_parse_calls(range)==9;
    }
    bool string_prepare() {
        auto& s=text_owner_;
        if(!s.abi&&!s.narrow)return true;
        if(!s.primary||s.policy!=units_.narrow||!s.allocator||!alloc_concrete(s.allocator)||
           (s.abi&&s.abi_type->complete!=(s.narrow!=nullptr)))return false;
        if(s.abi)++alloc_.requests;
        if(s.narrow) {
            if(alloc_.concrete_default!=s.heap_init||!s.heap_init)return false;
            alloc_.requests+=3;
        }
        return true;
    }
    bool string_instance(const SpecializationKey& key,const Entity* e) {
        if(!string_operator_instance(key,e))return false;
        if(e&&e==string_operators_.dependent)return true;
        auto& s=text_owner_;
        if(!s.primary||key.primary!=s.primary)return true;
        if(wide_string_type(e))return true;
        if(!e||e->kind!=EntityKind::Class||!key.arguments)return false;
        const auto* c=static_cast<const ClassEntity*>(e);
        const auto* f=c->templ;
        if(!f||f->pattern!=s.primary||f->argument_count!=3||!f->arguments||
           f->explicit_instantiation||f->extern_instantiation||f->definition||f->definition_parameters||
           f->dependent||f->partial||f->specialization_location!=s.first||f->alias_stand_in||
           f->role!=TemplateRole::Specialization||f->primary_arguments||c->key!=s.primary->key||
           c->name!=s.primary->name||c->owner!=s.primary->owner)return false;
        if(!s.narrow&&(c!=s.abi_type||c->complete||c->scope||c->layout!=FactState::NotStarted||
           f->definition_state!=FactState::NotStarted||f->explicit_specialization||f->dependent_repeats))return false;
        if(s.narrow) {
            if(c!=s.narrow||!s.alias||f->dependent_repeats!=1u+unsigned(s.abi!=nullptr)+narrow_layout_.requests)return false;
            if(key.count==1) {
                if((s.keys&1)||key.arguments==f->arguments||!same_type(key.arguments[0],f->arguments[0]))return false;
                s.keys|=1;
                return true;
            }
        }
        if(key.count!=3||key.arguments!=f->arguments||(s.keys&2))return false;
        s.keys|=2;
        return true;
    }

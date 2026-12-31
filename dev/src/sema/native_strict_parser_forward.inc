// SPDX-License-Identifier: Apache-2.0
// A same-process provider witness is required in addition to this local
// proof. Neither a declaration nor an ABI-compatible symbol authorizes it.
    struct ParserForward {
        bool enabled=false,active=false;
        const SimpleDecl* imported=nullptr;
        const FunctionDecl* decl=nullptr;
        const FunctionEntity *forward=nullptr,*target=nullptr;
        const Expr* call=nullptr;
        const Entity *input=nullptr,*output=nullptr;
        const EnumEntity* key=nullptr;
        uint32_t bytes=0,alignment=0,storage_offset=0,data_offset=0,size_offset=0,empty_offset=0;
    } parser_forward_;
    bool parser_forward_external(const FunctionEntity* f) {
        const auto* home=f?f->owner:nullptr;
        if(!home||home->kind!=ScopeKind::Namespace||home->parent!=graph_.global||
           !home->entity||home->entity->kind!=EntityKind::Namespace||!home->entity->name||
           !f->name||!query_lookup(home,f,false)||!explicit_abi_supported(f)||graph_.symbol_attributes(f)||
           f->denotes||f->befriending||f->placeholder_result||f->names_enclosing_statics||
           f->builtin!=BuiltinFunction::None||f->gnu_builtin!=GnuBuiltin::None||
           f->effects!=FunctionEffect::Default||f->noalias_result||f->returns_nonnull||
           f->no_inline||f->cold||f->system_nothrow||f->nodiscard_result)return false;
        const auto* ns=static_cast<const NamespaceEntity*>(home->entity);
        return ns->scope==home&&!ns->is_inline&&!ns->internal&&!ns->inline_members;
    }
    // Both sides must name the checked string alias. The second parameter
    // was imported by two different routes. Its entity, not its spelling,
    // must be the very same checked unsigned-byte enum on both routes.
    bool parser_forward_parameters(const FunctionEntity* f) {
        const auto* params=f->parameters;
        const auto* t=f->type->canonical;
        if(!params||params->ellipsis||params->has_defaults||params->parameters.size!=2||
           t->kind!=TypeKind::Function||t->param_count!=2||!t->params||t->variadic||t->function_cv||
           !pair_bool(t->element)||!string_const_ref(t->params[0])||!checked_type(t->params[1])||
           t->params[1]->kind!=TypeKind::LValueReference||t->params[1]->cv||
           !query_type(query_switch_,t->params[1]->element,PA::Enum))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* p=params->parameters[i];
            if(!p||p->explicit_object||p->default_argument||p->requirement_type_dependent||
               p->c_register_storage||!step(p->location)||
               !cast_reference_declarator(p->declarator,PK::OP_AMP,false,false))return false;
            const auto& s=p->specifiers;
            if(s.size!=2-i||s[1-i].kind!=DeclSpecKind::Name)return false;
            const auto* n=s[1-i].name;
            if(i) {
                if(!expected_param_name(n,query_switch_.key->name)||n->typename_keyword)return false;
            }else {
                bool request=false;
                if(!search_word(s[0],PK::KW_CONST)||!string_layout_name(n,request)||request||
                   n->global||graph_.names.find(f->owner,n->components[0].identifier)||
                   graph_.names.find(query_switch_.key->owner,n->components[0].identifier))return false;
            }
        }
        return true;
    }
    bool parser_forward_import() {
        auto& p=parser_forward_;
        const auto* f=p.forward;
        const auto& proto=*p.imported;
        if(!step(proto.location)||proto.declarators.size!=1)return false;
        const auto& x=proto.declarators[0];
        const auto* b=x.declared;
        const auto* w=x.declarator;
        const auto* g=function(b);
        // enum_import has already bound this precise sibling declaration
        // to a single namespace directive. No definition or redeclaration
        // in this unit may stand in for the separately verified provider.
        if(!parser_forward_external(g)||g->owner==f->owner||g->owner==p.key->owner||
           b!=g->owner->bindings||b->next||!g->owner->directives||g->owner->directives->next||
           g->owner->directives->scope!=p.key->owner||!binding_identity(b)||!b->ordinal||
           b->ordinal>=p.decl->declared->ordinal||!w||w->abstract||w->pack!=PackPosition::None||
           w->c_prototype_star||w->c_nested_type_attributes||w->suffixes.size!=1||
           !w->suffixes[0].qualifiers.empty()||w->suffixes[0].parameters!=g->parameters||
           g->defined||g->body||g->scope||g->definition_location||definitions_.contains(g)||
           g->internal_linkage||g->member||g->is_static||g->c_linkage||g->explicit_object||
           g->is_virtual||g->implicit||g->is_operator||g->deleted||g->defaulted||g->used||
           g->is_constexpr||g->is_consteval||g->is_inline||g->gnu_inline||g->always_inline||
           g->overloadable||g->unavailable||g->templated||g->instantiated||g->primary||
           g->explicit_specialization||g->explicit_instantiation||g->extern_instantiation||
           g->constraint_predicate||g->nothrow||g->exception_spec||g->noexcept_pending||
           graph_.throw_specification(g)||g->contracts||g->default_arguments||g->unanalyzed_body||
           g->demands||g->last_demand||!same_type(f->type,g->type)||!same_type(f->signature,g->signature)||
           !parser_forward_parameters(g))return false;
        p.target=g;
        return true;
    }
    bool parser_forward_declarations() {
        auto& p=parser_forward_;
        const auto* f=function(p.decl->declared);
        const Entity* args[2]{};
        const auto& relay=forward_query_;
        if(!parser_forward_external(f)||!parser_signature(p.decl,f,false,args)||
           !parser_forward_parameters(f)||f->scope->directives||f->owner->directives||
           p.decl->declared->kind!=BindingKind::Function||p.decl->declared->name!=f->name||
           !relay.ordinal||!relay.forward||relay.target!=query_switch_.f||
           relay.ordinal->owner!=f->owner||relay.forward->owner!=f->owner||
           p.key->owner==f->owner||p.key->owner!=relay.target->owner)return false;
        // The relay and the selector already prove the using-declaration.
        // Require the matching prototype preceding the sole definition,
        // even though their parameter names need not agree.
        const auto* b=p.decl->declared;
        const Binding* prior=nullptr;
        for(auto* line=f->owner->bindings;line;line=line->next) {
            if(!step(p.decl->location))return false;
            if(line->entity!=f)continue;
            if(line->kind!=BindingKind::Function||line->name!=f->name||line->declared_in!=f->owner||
               line->hidden||line->invisible||line->introduced_by_using||!binding_identity(line)||
               !line->ordinal||line->ordinal!=b->ordinal)return false;
            if(line==b) {
                if(!prior||prior->next!=b)return false;
            }else {
                if(prior)return false;
                prior=line;
            }
        }
        if(!prior||prior->next!=b||!args[0]||!args[1]||args[0]==args[1])return false;
        p.forward=f;p.input=args[0];p.output=args[1];
        return parser_forward_import();
    }
    // Reference conversions are interned. A const class reference may
    // share the implicit_object bit with a member receiver. Require a
    // free direct call and re-establish both actual lvalues independently.
    bool parser_forward_argument(const Expr* e,const Entity* param,const Type* formal) {
        const auto* x=e?e->facts:nullptr;
        const auto* c=x?x->conversion:nullptr;
        if(!pair_node(e)||e->kind!=ExprKind::Id||!expected_param_name(expected_id(e),param->name)||
           x->entity!=param||x->category!=ValueCategory::LValue||x->flags||
           !same_type(param->type,formal)||!same_type(x->type,formal->element)||
           !integral_ref(c)||c->rank!=ConversionRank::Exact||c->qualification||c->rvalue_reference||
           (c->implicit_object&&!string_const_ref(formal))||
           !same_type(c->target,formal)||!same_type(c->result,formal->element))return false;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool parser_forward_body() {
        auto& p=parser_forward_;
        const auto* body=p.forward->body->body;
        if(body->function_body_syntax!=kOrdinaryReturn||body->items.size!=1)return false;
        const auto* s=body->items[0];
        const auto* e=inert_return(s);
        const auto* g=p.target;
        if(!query_node(query_switch_,e,ExprKind::Call,PA::Bool,PA::Bool,true,g)||
           writer_selected(e)!=g||!step(s->location)||!same_type(e->facts->type,g->type->element)||
           e->facts->conversion->rank!=ConversionRank::Exact)return false;
        const auto* call=static_cast<const CallExpr*>(e);
        const auto* id=call->callee;
        const auto* n=expected_id(id);
        const auto* a=id?id->facts:nullptr;
        if(!pair_node(id)||id->kind!=ExprKind::Id||!plain_name(n)||n->components.size!=2||
           n->last().identifier!=g->name||!element_namespace(p.forward->scope,n,g->owner,1)||
           a->entity!=g||a->flags||a->conversion||a->category!=ValueCategory::LValue||
           !same_type(a->type,g->type)||!a->functions||a->functions->next||
           a->functions->binding!=p.imported->declarators[0].declared||call->arguments.size!=2||
           !parser_forward_argument(call->arguments[0],p.input,g->type->canonical->params[0])||
           !parser_forward_argument(call->arguments[1],p.output,g->type->canonical->params[1]))return false;
        ++out_.expressions;
        ++out_.lookup_identity_checks;
        p.call=call;
        return true;
    }
    bool parser_forward_edges() {
        const auto& p=parser_forward_;
        const auto* f=p.forward;
        const auto* g=p.target;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_||f->demand_mark||f->demand_node||f->odr_use_observations||
           f->definition_demanded||g->definition_demanded||!g->demand_mark||
           !g->demand_node||g->odr_use_observations!=1)return false;
        budget_-=uses->size();
        bool seen=false,root=false;
        for(const auto& u:*uses) {
            if(!u.target||u.target==f||u.caller==g)return false;
            if(u.target!=g&&u.caller!=f)continue;
            if(seen||u.caller!=f||u.target!=g||!u.call||u.expression!=p.call)return false;
            seen=true;
        }
        for(auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function||n->function==f)return false;
            if(n->function!=g)continue;
            if(root||!n->call||n!=g->demand_node)return false;
            root=true;
        }
        return seen&&root;
    }
    bool parser_prepare_forward() {
        auto& p=parser_forward_;
        if(!p.enabled)return !p.active;
        if(p.active||!p.decl||!p.imported||parser_active_||parser_entry_||parser_helper_||
           summaries_||grouped_observation_||allocation_role_||analyzer_.c_source()||unexpected_enrolled_||
           expected_provider_witness_||!text_owner_.verified||!query_switch_.f||!query_switch_.key||
           exhausted_||!out_.findings.empty())return false;
        p.key=query_switch_.key;
        if(!parser_forward_declarations()||!parser_forward_body()||!parser_forward_edges()||
           !string_readonly_request(p.input->type))return false;
        p.active=true;
        return true;
    }
    bool parser_forward_demand(const FunctionEntity* f) const {
        const auto& p=parser_forward_;
        return p.enabled&&p.active&&text_owner_.closed&&(f==p.forward||f==p.target);
    }
    bool parser_finish_forward() {
        auto& p=parser_forward_;
        if(!p.enabled)return !p.active;
        if(!p.active||exhausted_||!out_.findings.empty()||out_.functions!=1||
           out_.runtime_function_checks!=1||out_.runtime_call_checks||out_.checked_functions.size()!=1||
           out_.checked_functions[0]!=p.forward||out_.dormant_text_functions.size()!=3||
           out_.dormant_text_functions[0]!=query_switch_.f||out_.dormant_text_relays.size()!=2||
           out_.dormant_text_relays[0]!=forward_query_.ordinal||
           out_.dormant_text_relays[1]!=forward_query_.forward)return false;
        const auto* l=string_readonly_layout(p.input->type);
        if(!l||l->owner!=text_owner_.narrow||!l->storage||l->embedded||l->readers!=1)return false;
        p.bytes=static_cast<uint32_t>(l->owner->size);
        p.alignment=static_cast<uint32_t>(l->owner->alignment);
        p.storage_offset=static_cast<uint32_t>(l->storage->data_member->offset/8);
        p.data_offset=static_cast<uint32_t>(l->fields[StringLayout::Bytes]->data_member->offset/8);
        p.size_offset=static_cast<uint32_t>(l->fields[StringLayout::Size]->data_member->offset/8);
        p.empty_offset=static_cast<uint32_t>(l->fields[StringLayout::Empty]->data_member->offset/8);
        out_.runtime_call_checks=1;
        return true;
    }

    bool parser_interface() {
        if(!out_.findings.empty()||parser_active_==parser_forward_.active)return false;
        const auto* target=parser_active_?out_.parser.parse:parser_forward_.target;
        const auto* key=query_switch_.key;
        if(!target||!key||!key->definition||!target->owner||!key->owner||
           target->owner->parent!=graph_.global||key->owner->parent!=graph_.global||
           !key->owner->entity||!target->owner->entity)return false;
        auto& abi=out_.parser_interface;
        const auto save=[&](const auto& p) {
            abi.bytes=p.bytes;abi.alignment=p.alignment;abi.storage_offset=p.storage_offset;
            abi.data_offset=p.data_offset;abi.size_offset=p.size_offset;abi.empty_offset=p.empty_offset;
        };
        if(parser_active_)save(out_.parser);
        else {
            save(parser_forward_);
            out_.parser_forward={parser_forward_.forward,target,parser_forward_.call};
        }
        const auto append=[&](const auto* id) {
            if(!id||!id->length||id->length>1024)return false;
            abi.names.emplace_back(id->spelling,id->length);
            return true;
        };
        if(!append(target->owner->entity->name)||!append(target->name)||
           !append(key->owner->entity->name)||!append(key->name))return false;
        // enum_declaration proved a fixed byte and consecutive values.
        for(const auto& e:key->definition->enumerators)
            if(!step(e.location)||e.value||!append(e.name))return false;
        return abi.names.size()>4&&abi.names.size()<=68;
    }

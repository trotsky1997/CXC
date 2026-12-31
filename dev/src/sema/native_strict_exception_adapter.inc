// SPDX-License-Identifier: Apache-2.0
// A complete non-emitted adapter family for two message-owning interfaces,
// their four ABI leaves and one inline leaf. Validate the chosen overload,
// typed arguments, subobject plans and all uses before admitting any root.
    struct Adapters {
        enum Index : unsigned {
            Logic, Runtime, Length, Invalid, Range, Overflow, DomainText, DomainString,
            DomainDtor, LogicSized, RuntimeSized, LogicText, Count
        };
        const FunctionEntity* functions[Count]{};
        std::vector<Analyzer::NativeFunctionUse> expected;
        const DemandList* roots[7]{};
        unsigned definitions=0;
        bool closed=false;
    } adapters_;
    using A=Adapters;
    bool adapter_member(const FunctionEntity* f) const {
        if(f)for(auto* g:adapters_.functions)if(f==g)return true;
        return false;
    }
    // Definitions are in source order. The four ABI leaves and their
    // parents are identified by already checked interface declarations.
    const Record* adapter_record(unsigned i) const {
        if(messages_.size()!=4||i>=A::DomainText)return nullptr;
        const unsigned index=i<2?(i?3:0):i-2;
        const auto* home=messages_[index]->owner;
        if(!home||!home->entity||home->entity->kind!=EntityKind::Class)return nullptr;
        const auto* c=static_cast<const ClassEntity*>(home->entity);
        if(i<2) {
            if(!c->bases||!c->bases->base||c->bases->base->kind!=EntityKind::Class)return nullptr;
            c=static_cast<const ClassEntity*>(c->bases->base);
        }
        const auto it=seen_.find(c);
        if(it==seen_.end()||!it->second.adapter||!it->second.message||
           bool(it->second.sized)!=(i<2)||(i>=2&&it->second.message!=messages_[index]))return nullptr;
        return &it->second;
    }
    bool adapter_read(const FunctionEntity* f,const Entity* arg,const Expr* e,
                      const Type* required,unsigned slot) {
        const auto* target=s.text_owner_.methods[slot];
        const auto* call=s.writer_call(e,0,target);
        if(!call||!target||!target->has_implicit_object()||target->owner!=s.text_owner_.narrow->scope||
           !target->nothrow||target->is_virtual||target->type->param_count||target->type->function_cv!=kConst||
           !s.same_type(required,target->type->element)||!s.same_type(e->facts->type,required)||
           e->facts->flags!=kDirectCall||!s.writer_scalar(e)||!e->facts->conversion->initialization||
           !s.same_type(e->facts->conversion->target,required)||!s.same_type(e->facts->conversion->result,required)||
           call->callee->kind!=ExprKind::Member||call->callee->adl_only||call->callee->explicit_c_extension)
            return false;
        const auto& m=static_cast<const MemberExpr&>(*call->callee);
        const auto* cv=m.facts->conversion;
        if(m.op!=TokenKind::OP_DOT||!s.expected_param_name(m.member,target->name)||
           m.facts->flags!=kBoundMember||m.facts->entity!=target||!s.same_type(m.facts->type,target->type)||
           !s.str_op_binding(m.base,arg,false)||!cv||cv->form!=ConversionForm::Reference||
           !cv->implicit_object||cv->initialization||cv->first!=LvalueTransform::None||
           cv->second!=ValueConversion::None||cv->qualification||cv->constructor||cv->ambiguous||
           cv->argument||cv->after||cv->temporary||!s.same_type(cv->result,m.base->facts->type)||
           !cv->target||cv->target->kind!=TypeKind::LValueReference||!s.same_type(cv->target->element,cv->result))
            return false;
        adapters_.expected.push_back({f,target,true,e});
        return true;
    }
    bool adapter_head(const SpecialMemberDecl& d,const ClassEntity* c,bool local,bool text) {
        const auto* b=d.declared;
        const auto* f=s.function(b);
        const auto* n=d.name;
        const auto* w=d.declarator;
        const auto* home=f?f->scope:nullptr;
        if(!f||!home||!s.step(d.location)||!d.definition||d.attributes||d.initializer||
           !c||!c->scope||!d.body.body||!d.body.body->items.empty()||d.body.try_block||
           d.body.reserved_call||!d.body.ctor_initializer||d.body.ctor_initializer->initializers.size!=1||
           d.specifiers.size!=1||!token(d.specifiers[0],local?TokenKind::KW_EXPLICIT:TokenKind::KW_INLINE)||
           !w||!w->pointers.empty()||w->nested||w->attributes||w->abstract||w->c_prototype_star||
           w->c_nested_type_attributes||w->pack!=PackPosition::None||!n||n!=w->name||!s.plain_name(n)||
           n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=(local?1u:2u)||
           n->last().identifier!=c->name||n->components[0].identifier!=c->name||w->suffixes.size!=1||
           b->kind!=BindingKind::Function||b->declared_in!=c->scope||b->access!=Access::Public||
           b->introduced_by_using||b->hidden||b->invisible||!s.binding_identity(b)||!b->name||b->name!=f->name||
           f->owner!=c->scope||f->body!=&d.body||f->definition_location!=d.location+1||
           (local?f->definition_ordinal!=b->ordinal:f->definition_ordinal<=b->ordinal)||
           !s.isolated_at(c->owner,f->definition_ordinal)||f->inline_member!=local||
           !f->defined||!f->is_inline||!f->is_explicit||!f->constructor||f->destructor||f->is_operator||
           f->is_override||f->is_final||f->pure||f->overloadable||f->overrides_other_base||
           !f->has_implicit_object()||f->copy_kind!=CopyKind::None||f->used||f->definition_demanded||
           f->unanalyzed_body||f->implicit||f->is_virtual||f->inherited||f->overridden||f->deleted||
           f->defaulted||f->synthesized||f->is_consteval||f->is_constexpr||f->default_arguments||
           f->contracts||f->constraint_predicate||f->nothrow||f->noexcept_pending||f->exception_spec||
           f->primary||f->templated||f->template_parameters||f->templ||f->instantiated||f->explicit_instantiation||
           f->extern_instantiation||f->explicit_specialization||f->instantiation!=FactState::NotStarted||
           f->internal_linkage||f->c_linkage||f->naked||f->always_inline||f->gnu_inline||f->unavailable||
           f->noreturn||!s.explicit_abi_supported(f)||s.graph_.asm_label(f)||s.graph_.symbol_attributes(f)||
           s.graph_.throw_specification(f)||!function_type(f,1,false)||!IsVoid(f->type->element)||
           !s.same_type(b->type,f->type)||home->entity!=f||home->kind!=ScopeKind::Function||
           home->parent!=c->scope||home->directives||!home->bindings||home->bindings->next)return false;
        const auto* block=home->children;
        const auto& suffix=w->suffixes[0];
        const auto* p=suffix.parameters;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=home||block->bindings||block->children||
           block->directives||block->next_sibling||suffix.kind!=DeclaratorSuffixKind::Function||
           !suffix.qualifiers.empty()||RequiresClause(&suffix)||!p||p!=f->parameters||p->ellipsis||
           p->has_defaults||p->parameters.size!=1||!parameter(p->parameters[0])||
           !s.str_op_argument(f,0,text?Source::StrOpArg::Pointer:Source::StrOpArg::ConstRef))return false;
        const auto* entry=s.graph_.names.find(c->scope,f->name);
        unsigned count=0;
        for(auto* x=entry?entry->functions:nullptr;x;x=x->next) {
            if(!s.step(d.location))return false;
            if(s.function(x->binding)==f) {
                if(x->binding!=b)return false;
                ++count;
            }
        }
        return count==1;
    }
    bool adapter_body(const SpecialMemberDecl& d,const ClassEntity* c,unsigned index,const FunctionEntity* target) {
        const bool local=index==A::DomainText||index==A::DomainString;
        if(!target||!target->owner||!target->owner->entity||!target->constructor||target->used||
           target->definition_demanded||!adapter_head(d,c,local,index==A::DomainText))return false;
        const auto* f=s.function(d.declared);
        const auto* arg=f->scope->bindings->entity;
        const auto& mem=d.body.ctor_initializer->initializers[0];
        if(!s.expected_param_name(mem.name,target->owner->entity->name)||mem.braced||mem.pack||
           mem.list||adapters_.functions[index]||adapter_member(f))return false;
        if(index<2) {
            // These are real delegations to the private (pointer, byte
            // count) constructor. A C-string conversion loses embedded NULs.
            if(f->delegation!=&mem||f->delegate!=target||f->init_count||target->owner!=c->scope||
               mem.arguments.size!=2||target->type->param_count!=2||
               !adapter_read(f,arg,mem.arguments[0],target->type->params[0],42)||
               !adapter_read(f,arg,mem.arguments[1],target->type->params[1],44))return false;
        }else {
            if(f->delegation||f->delegate||f->init_count!=1||!f->inits||!c->bases||
               c->bases->base!=target->owner->entity||mem.arguments.size!=1||
               target->type->param_count!=1||!s.same_type(f->type->params[0],target->type->params[0])||
               !s.str_op_binding(mem.arguments[0],arg))return false;
            const auto& op=f->inits[0];
            // The conversion interner does not key on implicit_object.
            // The source role here is the actual sole operand of this
            // exact base initializer and the bound definition parameter.
            const auto* cv=mem.arguments[0]->facts->conversion;
            if(!s.same_type(cv->target,target->type->params[0])||cv->constructor||cv->after||cv->argument||
               cv->temporary||cv->ambiguous||cv->rank!=ConversionRank::Exact||cv->rvalue_reference||
               cv->function_lvalue||cv->initializer_list||op.base!=c->bases||op.member||
               op.mem_initializer!=&mem||op.default_initializer||op.constructor!=target||op.forwards||
               op.designated||op.inner_count||op.inner||op.parameter_copy)return false;
        }
        // In-class definitions have separate demand epochs. Out-of-line
        // initializers were resolved in the namespace root epoch instead.
        if(local) {
            const auto* n=f->demands;
            if(!n||n!=f->last_demand||!n->call||n->next||n->function!=target)return false;
        }else if(f->demands||f->last_demand)return false;
        adapters_.functions[index]=f;
        adapters_.expected.push_back({f,target,true,nullptr});
        return true;
    }
    bool adapter_leaf(Record& r,const ClassSpecifier& w,const Record* base) {
        const auto* c=r.type;
        const auto* dtor=c->destructor;
        const auto* v=c->virtuals;
        const auto& m=w.members;
        if(m.size!=3||!access(m[0])||m[1]->kind!=DeclKind::SpecialMember||m[2]->kind!=DeclKind::SpecialMember||
           adapters_.definitions!=3||!base||base!=adapter_record(A::Logic)||!base->destroy||!base->observe||
           c->layout!=FactState::NotStarted||c->members||c->last_member||c->member_count||c->declared_copy_kinds||
           c->copy_members!=FactState::NotStarted||c->implicit_default_constructor||c->default_constructor||
           c->copy_constructor||c->move_constructor||c->copy_assignment||c->move_assignment||
           !c->dynamic||!c->polymorphic||!v||v->vtable_size!=3||v->vtable||v->group||v->pure_count||
           v->key_function||v->virtual_base_count||v->virtual_bases||v->secondary_bases||
           v->primary_base!=c->bases||!deleting_operator(v->deleting_deallocator)||
           !dtor||dtor->owner!=c->scope||!dtor->implicit||!dtor->destructor||dtor->constructor||
           !dtor->defined||!dtor->is_virtual||dtor->is_override||dtor->vtable_slot||
           dtor->overridden!=base->destroy||!dtor->is_inline||!dtor->nothrow||dtor->deleted||dtor->body||
           dtor->scope||dtor->defaulted||dtor->templ||dtor->instantiated||invoked(dtor)||
           dtor->odr_use_observations||!function_type(dtor,0,false)||!IsVoid(dtor->type->element))return false;
        const auto& a=static_cast<const SpecialMemberDecl&>(*m[1]);
        const auto& b=static_cast<const SpecialMemberDecl&>(*m[2]);
        if(!adapter_body(a,c,A::DomainText,base->message)||
           !adapter_body(b,c,A::DomainString,adapters_.functions[A::Logic]))return false;
        r.destroy=dtor;
        r.observe=base->observe;
        adapters_.functions[A::DomainDtor]=dtor;
        adapters_.functions[A::LogicText]=base->message;
        return true;
    }
    bool adapter_finish() {
        auto& a=adapters_;
        const auto& str=s.text_owner_;
        if(!later_)return !a.definitions&&a.expected.empty();
        if(a.closed||!str.verified||!str.narrow||a.definitions!=6||later_count_!=6||
           later_!=a.functions[A::Logic]||a.expected.size()!=12)return false;
        const auto* uses=s.analyzer_.native_function_uses();
        if(!uses)return false;
        for(unsigned i=0;i<A::Count;++i) {
            const auto* f=a.functions[i];
            const unsigned calls=i==A::Logic?4u:unsigned(i==A::Runtime||i>=A::LogicSized);
            if(!f||f->used||f->definition_demanded||f->odr_use_observations!=calls||
               bool(f->demand_node)!=bool(calls)||bool(f->demand_mark)!=bool(calls)||
               (calls&&(!f->demand_node->call||f->demand_node->function!=f||!materialized_.contains(f))))
                return false;
            for(unsigned j=0;j<i;++j)if(f==a.functions[j])return false;
        }
        bool matched[12]{};
        for(const auto& edge:*uses) {
            if(!s.step(UINT32_MAX))return false;
            if(!adapter_member(edge.caller)&&!adapter_member(edge.target))continue;
            unsigned i=0;
            while(i<a.expected.size()&&!s.render_same(a.expected[i],edge))++i;
            if(i==a.expected.size()||matched[i])return false;
            matched[i]=true;
        }
        for(bool observed:matched)if(!observed)return false;
        // The two base reads are shared in one root epoch. The inline
        // leaf creates an intervening epoch for the logic-error overload.
        // Its following namespace definition must produce a second root.
        const FunctionEntity* expected[]={str.methods[42],str.methods[44],a.functions[A::LogicSized],
            a.functions[A::RuntimeSized],a.functions[A::Logic],a.functions[A::Logic],a.functions[A::Runtime]};
        unsigned roots=0;
        for(auto* n=s.graph_.root_demands;n;n=n->next) {
            if(!s.step(UINT32_MAX))return false;
            if(!adapter_member(n->function)&&n->function!=expected[0]&&n->function!=expected[1])continue;
            if(!n->call||roots>=7||!n->function||n->function!=expected[roots]||
               (roots!=4&&n!=n->function->demand_node))return false;
            a.roots[roots++]=n;
        }
        if(roots!=7||a.functions[A::DomainText]->demands!=a.functions[A::LogicText]->demand_node||
           a.functions[A::DomainString]->demands==a.functions[A::Logic]->demand_node)return false;
        for(auto* f:a.functions)s.out_.dormant_adapter_functions.push_back(f);
        s.out_.dormant_adapter_edges=a.expected.size();
        s.out_.dormant_adapter_roots=roots;
        a.closed=true;
        return true;
    }
public:
    bool adapter_definition(const SpecialMemberDecl& d,const Scope* owner) {
        auto& a=adapters_;
        const auto& str=s.text_owner_;
        const unsigned i=a.definitions;
        const auto* r=adapter_record(i);
        const auto* b=r?r->adapter:nullptr;
        if(!b||!str.narrow||!str.abi||!str.alias||str.abi->entity!=str.alias->entity||
           owner!=str.narrow->owner||r->type->owner!=owner||!d.declared||
           s.function(d.declared)!=s.function(b)||b->ordinal!=d.declared->ordinal||
           (i>=3&&!a.functions[A::DomainDtor]))return false;
        const auto* target=i<2?r->sized:a.functions[i==A::Overflow?A::Runtime:A::Logic];
        if(!adapter_body(d,r->type,i,target))return false;
        if(i<2)a.functions[A::LogicSized+i]=target;
        ++a.definitions;
        return true;
    }
    bool adapters_closed() const {return adapters_.closed;}
    bool adapter_string_edge(const Analyzer::NativeFunctionUse& edge) const {
        if(!adapters_.closed||!edge.expression)return false;
        for(const auto& a:adapters_.expected)if(s.render_same(a,edge))return true;
        return false;
    }
    bool adapter_root(const DemandList* node) const {
        if(!adapters_.closed)return false;
        // Roots 0 and 1 are the two reads checked by string_incoming.
        for(unsigned i=2;i<7;++i)if(node==adapters_.roots[i])return true;
        return false;
    }
private:

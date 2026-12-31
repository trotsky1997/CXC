// SPDX-License-Identifier: Apache-2.0
// Join the declaration slots with real, pre-deduplication observations.
// The store, policy and view observers still run their own independent
// closure checks. In particular, an extra caller is never absorbed merely
// because its callee already occurs in a demand list.
    bool string_service(const ClassEntity* c,unsigned base,unsigned count) {
        if(!c||!c->scope||c->scope->entity!=c||base+count>StringPlan::CopyView)return false;
        auto* b=c->scope->bindings;
        for(unsigned i=0;i<count;++i) {
            if(!step(UINT32_MAX)||!b)return false;
            if(b->kind==BindingKind::Function) {
                const auto* f=function(b);
                if(!f||f->owner!=c->scope||!f->member||b->declared_in!=c->scope||
                   b->introduced_by_using||!binding_identity(b)||!same_type(f->type,b->type))return false;
                text_owner_.services[base+i]=f;
            }
            b=b->next;
        }
        return true;
    }
    bool string_callee(unsigned slot,const Analyzer::NativeFunctionUse& edge) {
        using P=StringPlan;
        auto& s=text_owner_;
        const auto* f=edge.target;
        const auto* e=edge.expression;
        if(!f||!f->type||!edge.call||!slot||slot>=P::Count||f->used||f->deleted||f->is_virtual||f->contracts||
           !f->odr_use_observations||f->odr_use_observations==UINT8_MAX)return false;
        if(e) {
            if(e->kind!=ExprKind::Call||writer_selected(e)!=f||f->constructor||
               !s.expressions.insert(e).second)return false;
        }else if(!f->constructor&&(!f->is_operator||f->operator_token!=TokenKind::OP_ASS))return false;
        if(slot<P::StoreBase)return f==s.methods[slot];
        if(slot==P::MoveStore) {
            if(!e||!inline_dependency(f)||!f->instantiated||f->owner!=allocator_rt()||!f->primary||
               (s.services[slot]&&s.services[slot]!=f)||f->type->param_count!=1||!f->type->params||
               !f->type->params[0]||!f->type->element||f->type->params[0]->kind!=TypeKind::LValueReference||!same_type(f->type->params[0]->element,s.store->type)||
               f->type->element->kind!=TypeKind::RValueReference||!same_type(f->type->element->element,s.store->type))
                return false;
            s.services[slot]=f;
        }else if(slot==P::Trap) {
            if(!e||!alloc_builtin(static_cast<const CallExpr*>(e),GnuBuiltin::Trap)||
               f->gnu_builtin!=GnuBuiltin::Trap||f->type->param_count||!IsVoid(f->type->element)||
               f->defined||f->body||s.services[slot])return false;
            s.services[slot]=f;
        }
        if(s.services[slot]!=f)return false;
        if(slot<P::ViewBase)return inline_closure_.contains(f);
        if(slot<P::TraitsBase||slot==P::CopyView)return f->owner==views_.entries[0].instance->scope;
        if(slot<P::CopyView)return deferred_byte_operations_.contains(f);
        return true;
    }
    bool string_graph() {
        using P=StringPlan;
        auto& s=text_owner_;
        if(!s.narrow)return true;
        const auto* uses=analyzer_.native_function_uses();
        const auto* view=views_.entries[0].instance;
        if(s.verified||!uses||uses->size()>budget_||!s.policy||!s.policy->bases||!s.store||
           !s.policy->bases->base||s.policy->bases->base->kind!=EntityKind::Class||
           !view||!view->complete||!view->copy_constructor||!s.heap_init||!throw_.helper)return false;
        budget_-=uses->size();
        const auto* traits=static_cast<const ClassEntity*>(s.policy->bases->base);
        if(!unit_serviced_.contains(traits)||!inline_owners_.contains(s.store)||
           !string_service(s.store,P::StoreBase,P::ViewBase-P::StoreBase)||
           !string_service(view,P::ViewBase,P::TraitsBase-P::ViewBase)||
           !string_service(traits,P::TraitsBase,P::CopyView-P::TraitsBase))return false;
        s.services[P::CopyView]=view->copy_constructor;
        s.services[P::DefaultAllocator]=s.heap_init;
        s.services[P::ThrowFailure]=throw_.helper;
        s.assign=s.services[P::StoreTryAssign];s.assign_from=s.services[P::StoreTryAssignFrom];
        s.append=s.services[P::StoreTryAppend];s.length=s.services[P::TraitsLength];
        struct Body {
            const P::Row* row;
            unsigned call;
            ViewSet demands;
        };
        std::unordered_map<const FunctionEntity*,Body> bodies;
        for(unsigned j=0;j<127;++j) {
            const auto* row=P::rows()+j;
            auto& b=bodies[s.methods[row->slot]];
            b.row=row;b.call=0;
        }
        for(const auto& edge:*uses) {
            auto it=bodies.find(edge.caller);
            if(it==bodies.end())continue;
            auto& b=it->second;
            if(b.call>=8||!string_callee(b.row->calls[b.call],edge))return false;
            ++b.call;
            b.demands.insert(edge.target);
            ++s.edges;
        }
        for(auto& pair:bodies) {
            const auto* f=pair.first;
            auto& b=pair.second;
            if(!f||(b.call<8&&b.row->calls[b.call])||
               !view_demand_list(f->demands,b.demands,false))return false;
        }
        if(s.edges!=325||s.expressions.size()!=280)return false;
        s.verified=true;
        return true;
    }
    bool string_body(const FunctionEntity* f) const {
        return text_owner_.verified&&f&&text_owner_.members.contains(f);
    }
    bool string_view_edge(const Analyzer::NativeFunctionUse& e) const {
        return string_body(e.caller)&&e.call&&e.target&&view_complete_&&
            e.target->owner==view_complete_->scope;
    }
    // The analyzer can overwrite f->demand_node in a later epoch.
    // Reconcile the roots against the verified free operators and helpers.
    // Each nested producer independently checks its own demand list.
    bool string_incoming() {
        auto& s=text_owner_;
        const auto* uses=analyzer_.native_function_uses();
        const auto* dtor=s.narrow->destructor;
        if(!s.verified||!uses||uses->size()>budget_||!dtor||!dtor->implicit||dtor->deleted||
           !dtor->destructor||!alloc_quiet(dtor)||dtor->owner!=s.narrow->scope||dtor->body||dtor->scope||
           !inline_closure_.contains(s.services[StringPlan::MoveStore]))return false;
        budget_-=uses->size();
        std::unordered_map<const FunctionEntity*,unsigned> incoming;
        ViewSet roots;
        for(const auto& e:*uses) {
            const auto* g=e.target;
            if(!g||g==dtor||e.caller==dtor)return false;
            if(!s.members.contains(g)) {
                if(g->owner==s.narrow->scope||(e.caller&&e.caller->owner==s.narrow->scope&&
                   !s.members.contains(e.caller)))return false;
                continue;
            }
            if(!e.call||!e.caller)return false;
            if(string_operator_observed(e)||interfaces_.adapter_string_edge(e)||parser_read_edge(e))roots.insert(g);
            else if(!string_body(e.caller)&&!string_access_observed(e)&&
                    !string_fp_observed(e)&&!string_parse_observed(e))return false;
            ++incoming[g];
        }
        const bool adapters=interfaces_.adapters_closed();
        if(roots.size()!=(adapters?11u:9u)+(parser_active_?2u:0u))return false;
        for(const auto* f:s.members) {
            const unsigned count=incoming[f];
            if(!f||count>=UINT8_MAX||count!=f->odr_use_observations||bool(f->demand_mark)!=bool(count)||
               bool(f->demand_node)!=bool(count)||(count&&(!f->demand_node->call||f->demand_node->function!=f)))
                return false;
            s.incoming+=count;
        }
        // 237 internal targets, 36 established clients and two pairs
        // of reads in the separately checked exception adapter family.
        if(s.incoming!=(adapters?277u:273u)+(parser_active_?2u:0u))return false;
        roots.insert(string_operators_.roots[StringOperators::Less]);
        roots.insert(strings_.methods[0]);roots.insert(strings_.methods[1]);
        for(const auto* f:string_fp_.instances)roots.insert(f);
        for(const auto* f:parsing_.cases)roots.insert(f);
        roots.insert(floats_.functions[2]);
        if(roots.size()!=(adapters?26u:24u)+(parser_active_?2u:0u)||roots.contains(nullptr))return false;
        for(auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function||n->function==s.heap_init)return false;
            const auto* f=n->function;
            if(!roots.erase(f)) {
                if(s.members.contains(f)||string_operator_member(f)||s.roots.contains(f))return false;
                continue;
            }
            if(!n->call||!s.roots.insert(f).second)return false;
        }
        for(const auto* v:analyzer_.demanded_variables())
            if(!v||!step(UINT32_MAX)||v->owner==s.narrow->scope)return false;
        return roots.empty();
    }
    bool string_heap_use(const Analyzer::NativeFunctionUse& edge) const {
        const auto& s=text_owner_;
        return s.closed&&edge.target==s.heap_init&&edge.call&&!edge.expression&&
            (!edge.caller||edge.caller==s.methods[40]);
    }
    bool string_heap() {
        const auto& s=text_owner_;
        const auto* f=s.heap_init;
        if(!s.verified||!f||f!=alloc_.concrete_default||s.allocator!=alloc_.concrete||
           f->owner!=s.allocator->scope||f->used||f->deleted||!f->defined||!f->instantiated||
           !f->definition_demanded||!f->trivial||!f->defaulted||!f->constructor||!f->nothrow||f->type->param_count||
           f->scope||f->body||f->odr_use_observations!=6||!f->demand_node||!f->demand_node->call||
           f->demand_node->function!=f||f->demands||f->last_demand||alloc_.local_count||
           alloc_.projected||alloc_.alias||!alloc_.concrete_seen)return false;
        return true;
    }

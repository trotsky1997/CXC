// SPDX-License-Identifier: Apache-2.0
// Inside Check. A class containing private byte storage and its inline
// helpers can be present in an include without constructing any object.
// Classify only that case. No call, implicit construction, exported address
// or static storage is authorized by the absence proof.
    using FnSet=std::unordered_set<const FunctionEntity*>;
    std::unordered_set<const ClassEntity*> inline_owners_,inline_adapters_;
    FnSet inline_closure_,inline_instances_;
    bool owner_type(const Type* t) const {
        return t&&t->kind==TypeKind::Class&&t->entity&&t->entity->kind==EntityKind::Class&&
               inline_owners_.contains(static_cast<const ClassEntity*>(t->entity));
    }
    bool inline_class(const ClassDecl& d,const Scope* owner) {
        if(summaries_||allocation_role_||unexpected_enrolled_||expected_provider_witness_||
           !analyzer_.native_function_uses()||analyzer_.c_source()||!owner||
           owner->kind!=ScopeKind::Namespace||d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        if(!w||w->final||w->pack||w->attributes||w->storage||w->has_base_clause||
           w->members.size<2||w->members.size>256||!plain_name(w->name)||w->name->qualified()||
           w->name->typename_keyword)return false;
        const bool adapter=w->key==TokenKind::KW_STRUCT;
        if(!adapter&&w->key!=TokenKind::KW_CLASS)return false;
        const auto* entry=graph_.names.find(owner,w->name->last().identifier);
        const auto* tag=entry&&entry->type==entry->tag&&!entry->value?entry->tag:nullptr;
        if(!tag||!tag->entity||tag->entity->kind!=EntityKind::Class||tag->kind!=BindingKind::Type||
           tag->declared_in!=owner||tag->introduced_by_using||tag->invisible||!binding_identity(tag))return false;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        if(c->templ||!c->complete||c->anonymous||c->owner!=owner||c->name!=tag->name||c->key!=w->key||
           !c->scope||c->scope->parent!=owner||c->scope->kind!=ScopeKind::Class||c->scope->directives||
           c->scope->entity!=c||c->empty||c->dynamic||c->packed||c->pack||c->may_alias||
           c->inherits_constructors||c->has_conversion_functions||c->contains_volatile_or_union||
           c->contains_volatile||c->base_count||c->bases||!c->member_count||c->member_count>64||
           !c->type||c->type->kind!=TypeKind::Class||c->type->entity!=c||
           c->type->target!=target_model::Target::Linux)return false;
        // Reconcile the written members with the actual class scope.
        // No friends, static data, out-of-line bodies or unbound entries.
        const auto* field=c->members;
        unsigned pointers=0,count=0,ctors=0,dtors=0,deleted=0;
        FnSet members;
        for(const auto* item:w->members) {
            if(!item||!step(d.location))return false;
            if(item->kind==DeclKind::Access)continue;
            if(item->kind==DeclKind::SpecialMember) {
                const auto& m=static_cast<const SpecialMemberDecl&>(*item);
                const auto* b=m.declared;
                const auto* f=function(b);
                if(adapter||!b||b->declared_in!=c->scope||b->introduced_by_using||m.attributes||
                   !binding_identity(b)||
                   !f||f->owner!=c->scope||f->constructor==f->destructor||!f->member||f->is_static||
                   f->templated||f->implicit||f->is_virtual||f->used||f->is_consteval||f->contracts||
                   f->befriending||f->c_linkage||!explicit_abi_supported(f))return false;
                if(f->deleted) {
                    if(!f->constructor||!m.initializer||m.initializer->kind!=InitializerKind::Delete||
                       m.initializer->expression||m.body.body)return false;
                    ++deleted;continue;
                }
                if(!m.definition||!m.body.body||m.body.try_block||!f->defined||!f->is_inline||
                   !f->inline_member||f->body!=&m.body||!f->scope||!members.insert(f).second)return false;
                ctors+=f->constructor;dtors+=f->destructor;
                continue;
            }
            if(item->kind==DeclKind::Function) {
                const auto& fn=static_cast<const FunctionDecl&>(*item);
                const auto* b=fn.declared;
                const auto* f=function(b);
                if(!f||!b||b->declared_in!=c->scope||b->introduced_by_using||fn.attributes||
                   !binding_identity(b)||
                   !fn.body.body||fn.body.try_block||f->owner!=c->scope||!f->member||f->templated||
                   f->implicit||f->is_virtual||f->explicit_object||f->used||f->deleted||!f->defined||
                   !f->is_inline||!f->inline_member||!f->body||f->body!=&fn.body||!f->scope||
                   f->is_consteval||f->contracts||f->befriending||f->c_linkage||
                   !explicit_abi_supported(f)||!members.insert(f).second)return false;
                ctors+=f->constructor;dtors+=f->destructor;
                if(adapter&&(!f->is_operator||f->is_static))return false;
                continue;
            }
            if(item->kind!=DeclKind::Simple)return false;
            const auto& s=static_cast<const SimpleDecl&>(*item);
            if(s.attributes||s.decomposition||s.declarators.empty())return false;
            for(const auto& declarator:s.declarators) {
                const auto* b=declarator.declared;
                if(!b||!b->entity||b->declared_in!=c->scope||b->entity->owner!=c->scope||
                   b->introduced_by_using||!binding_identity(b)||!step(item->location))return false;
                if(const auto* f=function(b)) {
                    if(adapter||!f->deleted||!f->member||!declarator.initializer||
                       declarator.initializer->kind!=InitializerKind::Delete||
                       declarator.initializer->expression||f->is_virtual||f->used||!explicit_abi_supported(f))
                        return false;
                    ++deleted;continue;
                }
                if(!field||field->variable!=b->entity||field->ordinal!=count||
                   b->entity->kind!=EntityKind::Variable||field->packed||field->bit_field||
                   field->overlapping||declarator.initializer||
                   field->access!=(adapter?Access::Public:Access::Private))return false;
                const auto* v=static_cast<const VariableEntity*>(b->entity);
                const auto* t=v->type;
                if(!v->member||v->is_static||v->is_mutable||v->data_member!=field||v->member_initializer||
                   !t||t->cv||t->target!=c->type->target||!checked_type(t))return false;
                if(adapter) {
                    if(t->kind!=TypeKind::LValueReference||!owner_type(t->element)||t->element->cv)return false;
                } else if(t->kind==TypeKind::Pointer) {
                    if(!t->element||t->element->cv||t->element->kind!=TypeKind::Fundamental||
                       (t->element->fundamental!=FundamentalType::Char&&
                        t->element->fundamental!=FundamentalType::UnsignedChar))return false;
                    ++pointers;
                } else if(t->kind!=TypeKind::Fundamental||
                          (!wide_unsigned(t)&&t->fundamental!=FundamentalType::Char&&
                           t->fundamental!=FundamentalType::Bool))return false;
                ++count;field=field->next;
            }
        }
        if(field||count!=c->member_count||members.empty())return false;
        if(adapter) {
            if(count!=1||ctors||dtors||members.size()!=1||!inline_adapters_.insert(c).second)return false;
        } else if(pointers!=1||!ctors||dtors!=1||!deleted||!inline_owners_.insert(c).second)return false;
        inline_closure_.insert(members.begin(),members.end());
        ++out_.lookup_identity_checks;
        return true;
    }

    bool inline_edge_argument(const Type* t) const {
        if(t&&(t->kind==TypeKind::LValueReference||t->kind==TypeKind::RValueReference))t=t->element;
        return owner_type(t)||(t&&t->kind==TypeKind::Class&&t->entity&&t->entity->kind==EntityKind::Class&&
               inline_adapters_.contains(static_cast<const ClassEntity*>(t->entity)));
    }
    bool inline_dependency(const FunctionEntity* f) {
        if(!f||!f->defined||f->used||f->gnu_inline||f->always_inline||f->unavailable||f->deleted||f->member||f->templated||f->is_consteval||
           f->c_linkage||f->explicit_instantiation||f->explicit_specialization||f->contracts||f->befriending||
           !f->body||!f->body->body||f->body->try_block||f->body->ctor_initializer||!f->scope||
           !f->type||!f->type->canonical||!explicit_abi_supported(f))return false;
        const auto* t=f->type->canonical;
        if(t->kind!=TypeKind::Function||t->variadic||!t->param_count||t->param_count>8)return false;
        bool related=false;
        for(unsigned j=0;j<t->param_count;++j)related|=inline_edge_argument(t->params[j]);
        if(f->instantiated) {
            if(!f->primary||!related||!f->definition_demanded||f->owner!=f->primary->owner)return false;
            const auto it=inert_functions_.find(f->primary);
            if(it!=inert_functions_.end())return it->second.role==InertRole::RemoveReference&&
                t->param_count==1&&t->element->kind==TypeKind::RValueReference&&owner_type(t->element->element);
            return template_patterns_.contains(f->primary)&&constraint_proved(f);
        }
        if(!definitions_.contains(f)||!f->is_inline||!f->nothrow||!t->element||
           t->element->kind!=TypeKind::Fundamental||t->element->fundamental!=FundamentalType::Bool)
            return false;
        if(related)return true;
        // Only a checked-width output helper can be absorbed as a callee.
        return f->is_constexpr&&t->param_count==2&&wide_unsigned(t->params[0])&&
               t->params[1]->kind==TypeKind::LValueReference&&wide_unsigned(t->params[1]->element);
    }
    bool prepare_inline_closure() {
        if(inline_owners_.empty())return inline_closure_.empty();
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_||inline_closure_.size()>4096)return false;
        budget_-=uses->size();
        std::unordered_map<const FunctionEntity*,std::vector<const Analyzer::NativeFunctionUse*>> edges;
        for(const auto& use:*uses) {
            if(!use.target)return false;
            edges[use.caller].push_back(&use);
        }
        std::vector<const FunctionEntity*> pending(inline_closure_.begin(),inline_closure_.end());
        for(const auto* f:order_) {
            if(!step(UINT32_MAX))return false;
            if(!f||!f->type||!f->type->canonical||f->type->canonical->kind!=TypeKind::Function)return false;
            const auto* t=f->type->canonical;
            if(f->is_inline&&t->param_count&&inline_edge_argument(t->params[0])&&inline_dependency(f)&&
               inline_closure_.insert(f).second)pending.push_back(f);
        }
        for(std::size_t j=0;j<pending.size();++j) {
            const auto* f=pending[j];
            if(!step(UINT32_MAX)||!f||pending.size()>4096||f->odr_use_observations==UINT8_MAX)return false;
            auto it=edges.find(f);
            if(it==edges.end())continue;
            for(const auto* edge:it->second) {
                const auto* t=edge->target;
                if(!edge->call||!step(UINT32_MAX)||!explicit_abi_supported(t))return false;
                ++out_.inline_owner_calls;
                if(inline_closure_.contains(t))continue;
                if(inline_dependency(t)) {
                    inline_closure_.insert(t);
                    if(t->instantiated)inline_instances_.insert(t);
                    pending.push_back(t);
                }
            }
        }
        // No incoming edge may originate in a runtime body, a global
        // initializer or a default argument. Use pre-deduplication counts:
        // a call from main can share an epoch with a dormant helper.
        std::unordered_map<const FunctionEntity*,unsigned> counts;
        for(const auto& use:*uses) {
            if(!inline_closure_.contains(use.target))continue;
            if(!use.call||!use.caller||(!inline_closure_.contains(use.caller)&&!string_body(use.caller)&&
               !string_access_observed(use)))return false;
            ++counts[use.target];
        }
        for(const auto* f:pending) {
            if(f->odr_use_observations!=counts[f]||f->used||f->explicit_instantiation||
               f->gnu_inline||f->always_inline||f->unavailable||f->overloadable||f->unanalyzed_body||
               f->explicit_specialization||(!f->is_inline&&!f->instantiated))return false;
        }
        for(const auto* f:analyzer_.explicit_instantiations())
            if(!step(UINT32_MAX)||inline_closure_.contains(f))return false;
        out_.inline_owner_classes=inline_owners_.size()+inline_adapters_.size();
        out_.inline_owner_instances=inline_instances_.size();
        out_.inline_owner_functions=std::move(pending);
        return true;
    }

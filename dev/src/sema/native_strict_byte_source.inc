// SPDX-License-Identifier: Apache-2.0
// Same-unit, by-value byte record and scalar graph. Only the previously
// checked immutable selectors can build a record, only a direct call may
// introduce one, and the sole pointer result role returns literal storage.
// All other pointer expressions, mutation and partial paths are excluded.
    struct ByteFrame {
        std::unordered_set<const Entity*> values;
        const VariableEntity* object=nullptr;
    };
    std::unordered_set<const FunctionEntity*> byte_functions_;
    const FunctionEntity* byte_text_=nullptr;

    bool byte_register_enum(const Type* t) {
        if(!enum_type(t)||!checked_type(t)||t->target!=target_model::Target::Linux)return false;
        auto& types=out_.bytes.enumerations;
        for(const auto* u:types)if(u==t->canonical)return true;
        if(types.size()>=64)return false;
        types.push_back(t->canonical);
        return true;
    }
    bool byte_enum(const Type* t) {
        if(!enum_type(t))return false;
        for(const auto* u:out_.bytes.enumerations)if(u==t->canonical)return true;
        return false;
    }
    bool byte_record(const Type* t) {
        return t&&t->kind==TypeKind::Class&&ClassOf(t)==out_.bytes.record&&
            same_type(t->unqualified,out_.bytes.record->type);
    }
    bool byte_record_fields(const ClassEntity* cls) {
        const auto known=inert_byte_records_.find(cls);
        if(!cls||known==inert_byte_records_.end()||known->second!=6||cls->member_count!=6||
           cls->layout!=FactState::Done||!NativeStrictTemplateAudit::trivial_record(analyzer_,cls->type))return false;
        uint64_t size=0,alignment=0;
        if(!analyzer_.object_layout(cls->type,size,alignment)||size!=6||alignment!=1)return false;
        auto* field=cls->members;
        for(unsigned i=0;i<6;++i) {
            if(!field||field->ordinal!=i||field->offset!=i*8||!field->variable||field->variable->owner!=cls->scope||
               field->variable->kind!=EntityKind::Variable||field->access!=Access::Public||field->bit_field||
               field->overlapping||field->packed)return false;
            const auto* slot=static_cast<const VariableEntity*>(field->variable);
            if(slot->data_member!=field||slot->is_mutable||slot->member_initializer)
                return false;
            const auto* t=field->variable->type;
            if(!checked_type(t)||t->cv||(i<4?!byte_type(t):!byte_register_enum(t)))return false;
            out_.bytes.fields.push_back(field);
            field=field->next;
        }
        ++out_.object_layout_checks;
        return !field;
    }
    bool byte_signature(const FunctionEntity* f) {
        if(!f||!f->name||!f->scope||f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||
           !f->owner||f->owner->kind!=ScopeKind::Namespace||f->member||f->templated||f->is_consteval||
           f->is_operator||f->is_virtual||f->explicit_object||graph_.symbol_attributes(f)||f->instantiated||f->denotes||f->primary||f->contracts||
           f->implicit||f->c_linkage||f->internal_linkage||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->deleted||f->defaulted||f->used||f->noreturn||f->always_inline||
           f->noexcept_pending||f->exception_spec||f->unanalyzed_body||f->default_arguments||!f->parameters||f->parameters->has_defaults||
           f->parameters->ellipsis||!explicit_abi_supported(f)||!checked_type(f->type)||!f->defined||
           !f->body||!f->body->body||f->body->try_block||f->body->ctor_initializer||f->body->reserved_call||
           !definitions_.contains(f)||definitions_.at(f).body!=f->body)return false;
        const bool selector=live_selectors_.contains(f);
        if(selector!=f->is_inline||selector!=f->is_constexpr||selector!=f->inline_member||
           (selector?f->owner!=out_.bytes.record->owner:f->owner!=graph_.global))return false;
        const auto* t=f->type->canonical;
        if(t->kind!=TypeKind::Function||t->function_cv||t->variadic||!t->param_count||t->param_count>2||
           t->param_count!=f->parameters->parameters.size||!t->params||!checked_type(t->element)||t->element->cv)
            return false;
        for(unsigned i=0;i<t->param_count;++i)if(!byte_register_enum(t->params[i]))return false;
        out_.bytes.inputs+=t->param_count;
        if(selector) {
            if(t->param_count!=1)return false;
            if(byte_record(t->element)) {
                ++out_.bytes.outputs;
                return out_.bytes.outputs==1;
            }
            return pair_bool(t->element);
        }
        if(f==byte_text_)return t->param_count==1&&search_type(t->element,SearchType::Read);
        return pair_bool(t->element)||uint32(t->element)||byte_register_enum(t->element);
    }
    void prepare_byte_graph() {
        if(summaries_||grouped_observation_||allocation_role_||unexpected_enrolled_||expected_provider_witness_||
           analyzer_.c_source()||!out_.findings.empty()||out_.integral.record||!out_.checked_tls.empty()||
           live_selectors_.empty()||order_.size()>256)return;
        const ClassEntity* cls=nullptr;
        for(const auto* f:order_) {
            if(!step(UINT32_MAX))return;
            if(selectors_.contains(f))continue;
            const auto* sig=f->type->canonical;
            if(live_selectors_.contains(f)&&selector_record(sig->element)) {
                if(cls)return;
                cls=ClassOf(sig->element);
            }else if(!f->is_inline&&sig->param_count==1&&search_type(sig->element,SearchType::Read)) {
                if(byte_text_)return;
                byte_text_=f;
            }
        }
        if(!cls||!byte_text_)return;
        out_.bytes.record=cls;
        if(!byte_record_fields(cls)) {
            unknown(UINT32_MAX,"byte graph requires one padding-free six-field record");return;
        }
        for(const auto* f:order_) {
            if(selectors_.contains(f))continue;
            if(!byte_signature(f)||!byte_functions_.insert(f).second) {
                unknown(UINT32_MAX,"byte graph requires closed, non-overlapping typed signatures");return;
            }
            out_.bytes.functions.push_back(f);
        }
    }
    bool byte_parameters(const FunctionEntity* f,ByteFrame& frame) {
        const auto* t=f->type->canonical;
        auto* b=f->scope->bindings;
        for(uint32_t i=0;i<t->param_count;++i) {
            const auto* p=f->parameters->parameters[i];
            if(!p||p->explicit_object||p->default_argument||!search_scalar_declarator(p->declarator)||
               !exchange_parameter(f->scope,b,p->declarator->name->last().identifier,t->params[i])||
               b->hidden||b->invisible||b->introduced_by_using||!binding_identity(b)||
               !frame.values.insert(b->entity).second)return false;
            b=b->next;
        }
        return !b;
    }

    bool byte_edge(const FunctionEntity* target,const Expr* e) {
        if(!target||!byte_functions_.contains(target)||target==byte_text_||target==function_||
           !e||e->kind!=ExprKind::Call||!e->facts||e->facts->entity!=target||
           e->facts->category!=ValueCategory::PRValue||out_.bytes.calls.size()>=4096)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* id=call.callee;
        const auto* sig=target->type->canonical;
        if(!id||id->kind!=ExprKind::Id||!pair_node(id)||id->facts->flags||id->facts->conversion||
           id->facts->category!=ValueCategory::LValue||id->facts->entity!=target||
           !same_type(id->facts->type,target->type)||!same_type(e->facts->type,sig->element)||
           sig->param_count!=call.arguments.size)return false;
        const auto* n=static_cast<const IdExpr*>(id)->name;
        if(!plain_name(n)||n->last().identifier!=target->name||
           (function_->owner==target->owner?!expected_param_name(n,target->name):
            !element_namespace(function_->scope,n,target->owner,1)))return false;
        out_.bytes.calls.push_back({function_,target,e});
        edges_.push_back({function_,target,e->location});
        ++out_.lookup_identity_checks;
        ++out_.selected_call_checks;
        ++out_.runtime_call_checks;
        return true;
    }
    // An active selector reached this point only after selector_candidate
    // covered its entire expression and reconciled the actual demand set.
    // Consume every selected call and six-field initializer exactly once.
    bool byte_selector(const Selector& row) {
        if(row.owner!=function_||!row.byte_compatible||row.selected.size()!=row.calls||
           row.aggregates.size()!=row.initializers||
           (byte_record(result_)?!row.initializers:row.initializers!=0))return false;
        for(const auto* t:row.referenced_enums)if(!byte_enum(t))return false;
        for(const auto& call:row.selected) {
            if(call.caller!=function_||!live_selectors_.contains(call.callee)||
               !byte_edge(call.callee,call.expression))return false;
        }
        for(const auto& a:row.aggregates) {
            if(a.function!=function_||a.record!=out_.bytes.record||!a.expression||
               a.expression->kind!=ExprKind::BracedInit||out_.bytes.aggregates.size()>=256)return false;
            const auto& list=static_cast<const BracedInitList&>(*a.expression);
            if(list.elements.size!=6||list.has_c_designators||list.designators||list.union_member||list.result_source||
               !list.c_designators.empty())return false;
            for(unsigned i=0;i<6;++i) {
                const auto* field=out_.bytes.fields[i]->variable;
                if(!same_type(arithmetic_operand_type(list.elements[i]),field->type))return false;
            }
            out_.bytes.aggregates.push_back(a);
            ++out_.object_lifetime_checks;
        }
        ++out_.bytes.selector_functions;
        out_.expressions+=row.expressions;
        out_.statements+=2;
        ++out_.returns;
        ++out_.bytes.returns;
        return true;
    }
    bool byte_conversion(const Expr* e,const Type* dest,bool init) {
        const auto* x=e->facts;
        const auto* c=x->conversion;
        if(!pair_standard(c)||c->constructor||c->argument||c->rvalue_reference||c->initialization!=init||
           !same_type(c->target,dest)||!same_type(c->result,dest->unqualified)||
           c->first!=(x->category==ValueCategory::PRValue?LvalueTransform::None:LvalueTransform::LvalueToRvalue))
            return false;
        ++out_.conversion_checks;
        if(c->second==ValueConversion::None)return same_type(x->type->unqualified,c->result);
        // The only implicit numeric conversion is a nonnegative literal
        // or an unsigned byte into a 32-bit unsigned result.
        return c->second==ValueConversion::IntegralConversion&&uint32(c->result)&&
            (byte_type(x->type)||(int32(x->type)&&e->kind==ExprKind::Literal&&x->value<=INT32_MAX));
    }
    bool byte_call(const ByteFrame& frame,const Expr* e,unsigned depth,bool deduced=false) {
        const auto* x=e->facts;
        if(e->kind!=ExprKind::Call||x->flags!=(deduced?(kDirectCall|kImplicit):kDirectCall)||
           !x->entity||x->entity->kind!=EntityKind::Function)return false;
        const auto* target=static_cast<const FunctionEntity*>(x->entity);
        if(!byte_edge(target,e))return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* sig=target->type->canonical;
        for(unsigned i=0;i<call.arguments.size;++i) {
            const auto* a=call.arguments[i];
            if(!a||a->kind!=ExprKind::Id||!byte_value(frame,a,sig->params[i],depth+1,true))return false;
        }
        if(byte_record(sig->element))++out_.object_lifetime_checks;
        return true;
    }
    bool byte_member(const ByteFrame& frame,const Expr* e,unsigned depth) {
        const auto& m=static_cast<const MemberExpr&>(*e);
        const auto* v=e->facts->entity;
        if(!v||v->kind!=EntityKind::Variable||v->owner!=out_.bytes.record->scope||
           m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,v->name)||e->facts->flags||
           !pair_node(m.base)||m.base->facts->conversion||!byte_record(m.base->facts->type))return false;
        const auto* field=static_cast<const VariableEntity*>(v)->data_member;
        if(!field||field->variable!=v||field->ordinal>=6||out_.bytes.fields[field->ordinal]!=field||
           !same_type(e->facts->type->unqualified,v->type)||e->facts->type->cv!=m.base->facts->type->cv)
            return false;
        if(m.base->kind==ExprKind::Id) {
            if(!frame.object||m.base->facts->entity!=frame.object||m.base->facts->flags||
               !same_type(m.base->facts->type,frame.object->type)||m.base->facts->category!=ValueCategory::LValue||
               e->facts->category!=ValueCategory::LValue||
               !expected_param_name(static_cast<const IdExpr*>(m.base)->name,frame.object->name))return false;
        }else if(e->facts->category!=ValueCategory::XValue||!byte_call(frame,m.base,depth+1))return false;
        ++out_.member_access_checks;
        ++out_.bytes.field_reads;
        return true;
    }
    bool byte_value(const ByteFrame& frame,const Expr* e,const Type* dest,unsigned depth,bool init,
                    bool returned=false) {
        if(depth>32||!pair_node(e)||!checked_type(dest)||!byte_conversion(e,dest,init))return false;
        const auto* x=e->facts;
        if(e->kind==ExprKind::Call)return byte_call(frame,e,depth);
        if(e->kind==ExprKind::Member)return byte_member(frame,e,depth);
        if(e->kind==ExprKind::Id) {
            const auto* id=x->entity;
            const auto* n=static_cast<const IdExpr*>(e)->name;
            if(enumerator_value(e))return x->flags==kFolded&&byte_enum(x->type)&&
                id&&plain_name(n)&&n->last().identifier==id->name;
            return id&&frame.values.contains(id)&&!x->flags&&
                x->category==(returned?ValueCategory::XValue:ValueCategory::LValue)&&
                same_type(x->type,id->type)&&expected_param_name(n,id->name);
        }
        if(x->entity||x->category!=ValueCategory::PRValue)return false;
        if(e->kind==ExprKind::Literal) {
            const auto& l=static_cast<const LiteralExpr&>(*e);
            return int32(x->type)&&uint32(dest)&&x->value<=INT32_MAX&&x->flags==(x->value?0u:kNullLiteral)&&
                !l.floating&&!l.imaginary&&!l.bit_int&&!l.has_string_value;
        }
        if(e->kind!=ExprKind::Binary||x->flags||!pair_bool(x->type))return false;
        const auto& b=static_cast<const BinaryExpr&>(*e);
        const auto* u=arithmetic_operand_type(b.left);
        const auto* v=arithmetic_operand_type(b.right);
        if(!u||!v||!same_type(u,v))return false;
        if(b.op==TokenKind::OP_EQ||b.op==TokenKind::OP_NE) {
            if(!byte_enum(u)&&!uint32(u))return false;
        }else if((b.op!=TokenKind::OP_LAND&&b.op!=TokenKind::OP_LOR)||!pair_bool(u))return false;
        return byte_value(frame,b.left,u,depth+1,false)&&byte_value(frame,b.right,v,depth+1,false);
    }
    bool byte_local(ByteFrame& frame,const Decl* decl) {
        if(!decl||decl->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        if(d.attributes||d.decomposition||d.declarators.size!=1||d.specifiers.size!=2||
           !search_word(d.specifiers[0],TokenKind::KW_CONST))return false;
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* init=x.initializer;
        if(!b||!b->name||!b->declared_in||b->declared_in->kind!=ScopeKind::Block||
           !enclosing_scope(function_->scope,b->declared_in)||b->kind!=BindingKind::Variable||
           b->hidden||b->invisible||b->introduced_by_using||!b->entity||b->entity->kind!=EntityKind::Variable||
           b->entity->owner!=b->declared_in||b->entity->name!=b->name||!automatic(b->entity)||
           !search_scalar_declarator(x.declarator)||!expected_param_name(x.declarator->name,b->name)||
           !init||init->kind!=InitializerKind::Assign||init->array_copy||!init->arguments.empty()||
           init->array_element||init->parenthesized_aggregate)return false;
        // Local bindings can carry the conservative block-dependence marker.
        // Resolve it here only to this concrete, const enum or one verified
        // complete record, without broadening general binding_identity.
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* lookup=graph_.names.find(b->declared_in,b->name);
        if(!lookup||lookup->value!=b||!v->defined||v->is_static||v->is_extern||v->is_thread_local||
           v->member||v->structured_binding||v->is_constexpr||v->is_inline||v->is_mutable||v->constructor||
           v->templ||v->alignment_request||v->c_scope_cleanup||v->uninitialized||v->init_capture||
           v->initializer_pending||v->asm_gpr||graph_.asm_label(v)||graph_.symbol_attributes(v)||
           graph_.object_alias_index.find(v)!=PointerMap::kMissing||
           !checked_type(v->type)||v->type->dependence==2||v->type->cv!=kConst||!same_type(v->type,b->type))
            return false;
        const auto* e=init->expression;
        if(!e||e->kind!=ExprKind::Call)return false;
        ++out_.object_lifetime_checks;
        if(byte_record(v->type)) {
            if(!search_word(d.specifiers[1],TokenKind::KW_AUTO)||!pair_node(e)||e->facts->conversion||
               !same_type(e->facts->type,v->type->unqualified)||!byte_call(frame,e,1,true))return false;
            frame.object=v;
            out_.bytes.locals.push_back({function_,v,e});
            return true;
        }
        return d.specifiers[1].kind==DeclSpecKind::Name&&byte_enum(v->type->unqualified)&&
            byte_value(frame,e,v->type,1,true)&&frame.values.insert(v).second;
    }
    bool byte_return(const ByteFrame& frame,const Stmt* item) {
        const auto* e=inert_return(item);
        if(!e||item->selection_init||!step(e->location))return false;
        if(function_==byte_text_) {
            Query q;
            std::string text;
            if(out_.bytes.literals.size()>=256||!query_literal(q,e,QueryAtom::Read,false,&text))return false;
            out_.bytes.literals.push_back({function_,e,std::move(text)});
            ++out_.expressions;
            ++out_.conversion_checks;
        }else if(!byte_value(frame,e,result_,1,true,true))return false;
        ++out_.returns;
        ++out_.bytes.returns;
        ++out_.statements;
        return true;
    }
    bool byte_switch(const ByteFrame& frame,const ConditionalLoopStmt& sw,bool& done) {
        const auto* test=sw.condition.expression;
        if(!sw.body||sw.body->kind!=StmtKind::Compound||sw.body->selection_init||sw.condition.declaration||
           !test||test->kind!=ExprKind::Id||!test->facts||!frame.values.contains(named(test))||
           !byte_enum(test->facts->type)||!byte_value(frame,test,test->facts->type,1,false))return false;
        const auto& block=static_cast<const CompoundStmt&>(*sw.body);
        if(block.items.empty()||block.items.size>257)return false;
        std::array<bool,256> labels{};
        ++out_.bytes.switches;
        out_.statements+=2;
        for(const auto* arm:block.items) {
            if(!arm||(arm->kind!=StmtKind::Case&&arm->kind!=StmtKind::Default))return false;
            do {
                if(!step(arm->location)||arm->selection_init)return false;
                ++out_.statements;
                if(arm->kind==StmtKind::Default) {
                    if(done)return false;
                    done=true;
                }else {
                    const auto& c=static_cast<const CaseStmt&>(*arm);
                    if(c.range_end||c.converted_high||c.converted>255||labels[c.converted]||
                       !enumerator_value(c.value)||c.value->facts->value!=c.converted||
                       !byte_value(frame,c.value,test->facts->type,1,false))return false;
                    labels[c.converted]=true;
                    ++out_.bytes.cases;
                }
                arm=LabelBody(*arm);
                if(!arm)return false;
            }while(arm->kind==StmtKind::Case||arm->kind==StmtKind::Default);
            if(!byte_return(frame,arm))return false;
        }
        return true;
    }
    bool byte_body(const FunctionEntity* f,const Definition& definition) {
        ByteFrame frame;
        if(!byte_functions_.contains(f)||out_.bytes.fields.size()!=6||!byte_parameters(f,frame))return false;
        const auto selector=live_selectors_.find(f);
        if(selector!=live_selectors_.end())return byte_selector(selector->second);
        const auto& body=definition.body->body->items;
        if(body.empty()||body.size>256)return false;
        bool done=false;
        ++out_.statements;
        for(const auto* item:body) {
            if(done||!item||!step(item->location)||item->selection_init)return false;
            if(item->kind==StmtKind::Declaration) {
                if(item!=body[0]||!byte_local(frame,static_cast<const DeclarationStmt*>(item)->declaration))
                    return false;
                ++out_.statements;
            }else if(item->kind==StmtKind::Switch) {
                if(!byte_switch(frame,static_cast<const ConditionalLoopStmt&>(*item),done))return false;
            }else if(const auto* i=search_if(item)) {
                const auto* cond=i->condition.expression;
                if(!cond||!cond->facts||!pair_bool(cond->facts->type)||
                   !byte_value(frame,cond,cond->facts->type,1,false)||!byte_return(frame,i->then_branch))
                    return false;
                ++out_.statements;
            }else {
                if(!byte_return(frame,item))return false;
                done=true;
            }
        }
        return done;
    }
    bool byte_closed() {
        const auto& p=out_.bytes;
        if(!out_.checked_objects.empty()||!out_.checked_static_members.empty()||!out_.checked_pair_functions.empty()||
           !out_.inline_tags.empty()||!out_.checked_tls.empty()||!out_.unexpected_local_plans.empty()||
           p.functions.size()!=out_.checked_functions.size()||p.outputs!=1||!p.selector_functions||p.literals.empty()||
           p.aggregates.empty()||p.calls.size()!=edges_.size()||p.selector_functions!=live_selectors_.size()||
           p.returns!=out_.returns||p.functions.size()!=out_.functions)return false;
        for(const auto* v:out_.value_only_constants)
            if(!step(UINT32_MAX)||!v||v->is_inline||!namespace_constants_.contains(v))return false;
        // The ODR counter includes occurrences in otherwise dormant
        // selectors. Reconcile all uses, without treating those additional
        // expressions as runtime edges, and prove the root closure anew.
        std::unordered_map<const FunctionEntity*,unsigned> uses;
        std::unordered_set<const FunctionEntity*> roots,live;
        for(const auto& call:p.calls) {
            if(!step(call.expression->location))return false;
            ++uses[call.callee];
            if(!call.caller->inline_member)roots.insert(call.callee);
        }
        for(const auto& entry:selectors_)for(const auto& call:entry.second.selected) {
            if(!step(call.expression->location))return false;
            if(byte_functions_.contains(call.callee))++uses[call.callee];
        }
        // Void-pointer bridges are definition-only. Verify even their
        // opaque C call demands by identity and multiplicity. No bridge or
        // external C declaration can be a runtime node in this graph.
        if(deferred_byte_operations_.size()!=out_.byte_bridge_declaration_checks)return false;
        std::unordered_map<const FunctionEntity*,unsigned> bridges;
        for(const auto* f:deferred_byte_operations_) {
            if(!step(UINT32_MAX)||f->odr_use_observations||f->demand_node||!f->body||!f->body->body||
               f->body->body->items.size!=1)return false;
            const auto* e=bare(inert_return(f->body->body->items[0]));
            if(!e||e->kind!=ExprKind::Call||!e->facts||!e->facts->entity||
               e->facts->entity->kind!=EntityKind::Function)return false;
            ++bridges[static_cast<const FunctionEntity*>(e->facts->entity)];
        }
        for(auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX))return false;
            if(!byte_functions_.contains(n->function)) {
                const auto b=bridges.find(n->function);
                if(b!=bridges.end()) {
                    if(!n->call||n->function->demand_node!=n||b->second>=UINT8_MAX||
                       n->function->odr_use_observations!=b->second)return false;
                    bridges.erase(n->function);
                    continue;
                }
                // These two declaration-only families have already proved
                // *every* incoming observation in check_inert_demands().
                bool audited=false;
                for(const auto* f:out_.dormant_searches)if(n->function==f)audited=true;
                for(const auto* f:out_.dormant_text_callees)if(n->function==f)audited=true;
                if(!audited||!n->call)return false;
                continue;
            }
            if(!n->call||!roots.erase(n->function))return false;
            live.insert(n->function);
        }
        if(!roots.empty()||!bridges.empty())return false;
        for(const auto& witness:graph_.constant_call_proofs)
            if(!step(UINT32_MAX)||byte_functions_.contains(witness.function))return false;
        for(auto i=p.functions.size();i;--i) {
            const auto* f=p.functions[i-1];
            if(f!=out_.checked_functions[i-1])return false;
            const auto count=uses[f];
            const auto* node=f->demand_node;
            if(count>=UINT8_MAX||count!=f->odr_use_observations||
               (count?(!node||node->function!=f||!node->call):node!=nullptr))return false;
            const auto it=live_selectors_.find(f);
            if(it==live_selectors_.end())continue;
            if(!live.contains(f))return false;
            for(const auto* target:it->second.callees)live.insert(target);
        }
        return true;
    }
    void finish_byte_graph() {
        if(out_.bytes.record&&out_.findings.empty()&&!byte_closed())
            unknown(UINT32_MAX,"byte record graph has an unresolved, extra or unobserved runtime demand");
    }

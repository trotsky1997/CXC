// SPDX-License-Identifier: Apache-2.0
// Unselected constexpr value selectors. Check both arms of every
// conditional, all aggregate elements, and the complete demand graph.
// There are no addresses, references, constructors or writes in this
// domain. A live demand keeps the function on the normal worklist.
    struct Selector {
        const FunctionEntity* owner=nullptr;
        std::unordered_set<const Entity*> parameters;
        std::unordered_set<const FunctionEntity*> callees;
        // Retain actual expressions if this producer becomes live. No
        // declaration-only proof alone authorizes its runtime calls.
        std::vector<NativeStrictBytePlan::Call> selected;
        std::vector<NativeStrictBytePlan::Aggregate> aggregates;
        std::unordered_set<const Type*> referenced_enums;
        bool byte_compatible=true;
        unsigned expressions=0,calls=0,initializers=0;
    };
    std::unordered_set<const FunctionEntity*> selector_declarations_;
    std::unordered_map<const FunctionEntity*,Selector> selectors_;
    std::unordered_map<const FunctionEntity*,Selector> live_selectors_;
    bool selector_record(const Type* t) const {
        return t&&!t->cv&&t->kind==TypeKind::Class&&inert_byte_records_.contains(ClassOf(t));
    }
    bool selector_type(const Type* t) {
        return t&&!t->cv&&checked_type(t)&&t->target==target_model::Target::Linux&&
            (enum_type(t)||byte_type(t)||pair_bool(t)||uint32(t)||wide_unsigned(t)||selector_record(t));
    }
    bool selector_node(Selector& row,const Expr* e) {
        if(!e||!step(e->location)||!e->facts||!checked_type(e->facts->type)||
           e->facts->type->target!=target_model::Target::Linux||e->facts->type->dependence==2||
           (e->facts->flags&~(kDirectCall|kFolded|kNullLiteral))||row.expressions>=4096)return false;
        ++row.expressions;
        return true;
    }
    bool selector_term(Selector& row,const Expr* e,unsigned depth,bool base=false) {
        if(depth>64||!selector_node(row,e))return false;
        const auto* t=e->facts->type;
        const auto* raw=t->unqualified;
        if(raw&&raw->kind==TypeKind::Enum)row.referenced_enums.insert(raw);
        if(wide_unsigned(raw)||e->kind==ExprKind::Member||e->kind==ExprKind::Unary||e->kind==ExprKind::Paren||
           (e->kind==ExprKind::Binary&&static_cast<const BinaryExpr*>(e)->op!=TokenKind::OP_EQ&&
            static_cast<const BinaryExpr*>(e)->op!=TokenKind::OP_LOR&&
            static_cast<const BinaryExpr*>(e)->op!=TokenKind::OP_LAND))row.byte_compatible=false;
        const auto* cv=e->facts->conversion;
        if(!raw||(!selector_type(raw)&&!int32(raw))||
           (t->cv&&(!namespace_constants_.contains(named(e))||t->cv!=kConst)))return false;
        if(base) {
            if(!selector_record(t)||cv||e->kind!=ExprKind::Call)return false;
        } else {
            const auto first=e->facts->category==ValueCategory::PRValue?
                LvalueTransform::None:LvalueTransform::LvalueToRvalue;
            if(!pair_standard(cv)||cv->argument||cv->constructor||!checked_type(cv->target)||
               !checked_type(cv->result)||cv->first!=first||!same_type(cv->target,cv->result))return false;
            const auto* target=cv->result;
            if(wide_unsigned(target)||cv->rvalue_reference)row.byte_compatible=false;
            if(cv->second==ValueConversion::None) {
                if(!same_type(target,raw))return false;
            } else {
                // Signed inputs can only be nonnegative int literals
                // or selections between such literals. A narrowing to
                // a byte additionally requires a single in-range literal.
                if(cv->second!=ValueConversion::IntegralConversion||
                   !((int32(raw)&&(uint32(target)||wide_unsigned(target)))||
                     (uint32(raw)&&wide_unsigned(target))||
                     (byte_type(target)&&int32(raw)&&e->kind==ExprKind::Literal&&e->facts->value<=255)))
                    return false;
            }
        }
        if((e->facts->flags&kDirectCall)&&e->kind!=ExprKind::Call)return false;
        auto term=[&](const Expr* x){return selector_term(row,x,depth+1);};
        switch(e->kind) {
        case ExprKind::Id:{
            if(enumerator_value(e))return true;
            const auto* x=named(e);
            if(!x||e->facts->category!=ValueCategory::LValue||!same_type(t,x->type))return false;
            if(row.parameters.contains(x))return x->owner==row.owner->scope;
            row.byte_compatible=false;
            return namespace_constants_.contains(x)&&uint32(raw)&&x->owner==row.owner->owner;
        }
        case ExprKind::Literal:{
            const auto& a=static_cast<const LiteralExpr&>(*e);
            return plain_prvalue(e)&&!a.floating&&!a.imaginary&&!a.has_string_value&&!a.bit_int&&
                ((int32(t)&&e->facts->value<=INT32_MAX)||(uint32(t)&&e->facts->value<=UINT32_MAX));
        }
        case ExprKind::KeywordLiteral:{
            auto k=static_cast<const KeywordLiteralExpr&>(*e).keyword;
            return plain_prvalue(e)&&pair_bool(t)&&(k==TokenKind::KW_TRUE||k==TokenKind::KW_FALSE);
        }
        case ExprKind::Paren:{
            const auto* value=static_cast<const ParenExpr&>(*e).inner;
            return plain_prvalue(e)&&term(value)&&same_type(t,arithmetic_operand_type(value));
        }
        case ExprKind::Unary:{
            const auto& u=static_cast<const UnaryExpr&>(*e);
            return u.op==TokenKind::OP_LNOT&&plain_prvalue(e)&&pair_bool(t)&&term(u.operand)&&
                pair_bool(arithmetic_operand_type(u.operand));
        }
        case ExprKind::Binary:{
            const auto& b=static_cast<const BinaryExpr&>(*e);
            if(!plain_prvalue(e)||!term(b.left)||!term(b.right))return false;
            const auto* type=arithmetic_operand_type(b.left);
            if(!same_type(type,arithmetic_operand_type(b.right)))return false;
            if(b.op==TokenKind::OP_LAND||b.op==TokenKind::OP_LOR)return pair_bool(t)&&pair_bool(type);
            if(enum_type(type))return (b.op==TokenKind::OP_EQ||b.op==TokenKind::OP_NE)&&pair_bool(t);
            if(!uint32(type)&&!wide_unsigned(type))return false;
            switch(b.op) {
            case TokenKind::OP_MINUS:case TokenKind::OP_AMP:return same_type(t,type);
            case TokenKind::OP_EQ:case TokenKind::OP_NE:case TokenKind::OP_LT:
            case TokenKind::OP_LE:case TokenKind::OP_GT:case TokenKind::OP_GE:return pair_bool(t);
            default:return false;
            }
        }
        case ExprKind::Conditional:{
            const auto& a=static_cast<const ConditionalExpr&>(*e);
            return plain_prvalue(e)&&term(a.condition)&&pair_bool(arithmetic_operand_type(a.condition))&&
                term(a.then_expr)&&term(a.else_expr)&&same_type(t,arithmetic_operand_type(a.then_expr))&&
                same_type(t,arithmetic_operand_type(a.else_expr));
        }
        case ExprKind::Call:{
            const auto& c=static_cast<const CallExpr&>(*e);
            const auto* entity=e->facts->entity;
            if(e->facts->flags!=kDirectCall||e->facts->category!=ValueCategory::PRValue||
               !entity||entity->kind!=EntityKind::Function)return false;
            const auto* fn=static_cast<const FunctionEntity*>(entity);
            if(!selectors_.contains(fn)||fn->owner!=row.owner->owner||
               !selector_node(row,c.callee)||c.callee->kind!=ExprKind::Id||named(c.callee)!=fn||
               c.callee->facts->conversion||!same_type(c.callee->facts->type,fn->type))return false;
            const auto* sig=fn->type->canonical;
            if(!same_type(sig->element,t)||sig->param_count!=c.arguments.size)return false;
            for(uint32_t i=0;i<c.arguments.size;++i)
                if(!term(c.arguments[i])||!same_type(arithmetic_operand_type(c.arguments[i]),sig->params[i]))
                    return false;
            row.callees.insert(fn);
            row.selected.push_back({row.owner,fn,e});
            ++row.calls;
            return true;
        }
        case ExprKind::Member:{
            const auto& m=static_cast<const MemberExpr&>(*e);
            const auto* entity=e->facts->entity;
            if(!entity||entity->kind!=EntityKind::Variable||e->facts->category!=ValueCategory::XValue||
               m.op!=TokenKind::OP_DOT||!plain_name(m.member)||m.member->components.size!=1||
               m.member->global||m.member->last().identifier!=entity->name||
               !selector_term(row,m.base,depth+1,true))return false;
            const auto* parent=ClassOf(m.base->facts->type);
            const auto* field=static_cast<const VariableEntity*>(entity)->data_member;
            if(!parent||!field||field->variable!=entity||entity->owner!=parent->scope||
               !same_type(t,entity->type))return false;
            for(auto* p=parent->members;p;p=p->next) {
                if(!step(e->location))return false;
                if(field==p)return true;
            }
            return false;
        }
        case ExprKind::FunctionalCast:{
            const auto& a=static_cast<const FunctionalCastExpr&>(*e);
            if(!plain_prvalue(e)||a.type.size!=1||a.type[0].kind!=DeclSpecKind::Name||a.compound_type||
               a.aggregate||a.compound_storage||a.compound_static||a.compound_static_copy)return false;
            if(byte_type(t)) {
                if(a.braced||a.arguments.size!=1||t->fundamental!=FundamentalType::UnsignedChar)return false;
                const auto* literal=a.arguments[0];
                return term(literal)&&literal->kind==ExprKind::Literal&&int32(literal->facts->type)&&
                    literal->facts->value<=255&&same_type(t,arithmetic_operand_type(literal));
            }
            const auto* list=a.braced;
            if(a.arguments.size||!selector_record(t)||!selector_node(row,list)||!plain_prvalue(list)||
               list->facts->conversion||list->has_c_designators||list->designators||
               !same_type(list->facts->type,t))return false;
            const auto* parent=ClassOf(t);
            if(parent->owner!=row.owner->owner||parent->member_count!=list->elements.size)return false;
            const auto* field=parent->members;
            for(const auto* x:list->elements) {
                if(!field||!term(x)||!same_type(arithmetic_operand_type(x),field->variable->type))return false;
                field=field->next;
            }
            ++row.initializers;
            row.aggregates.push_back({row.owner,list,parent});
            return !field;
        }
        default:return false;
        }
    }

    bool selector_candidate(const FunctionEntity* f,Selector& row) {
        if(!f||!selector_declarations_.contains(f)||!f->is_inline||!f->is_constexpr||f->is_consteval||f->used||f->definition_demanded||
           f->implicit||f->deleted||f->is_virtual||f->explicit_object||f->member||f->is_operator||
           f->c_linkage||f->internal_linkage||f->denotes||f->noexcept_pending||f->exception_spec||
           f->templated||f->instantiated||f->explicit_specialization||f->extern_instantiation||
           f->explicit_instantiation||f->unanalyzed_body||!f->scope||f->scope->kind!=ScopeKind::Function||
           f->scope->entity!=f||!f->body||!f->body->body||!f->owner||f->owner->kind!=ScopeKind::Namespace||
           !f->owner->entity||f->owner->entity->kind!=EntityKind::Namespace||!f->owner->entity->name||
           f->body->try_block||f->body->ctor_initializer||f->body->reserved_call||!f->defined||
           !definitions_.contains(f)||definitions_.at(f).body!=f->body||!explicit_abi_supported(f)||
           !checked_type(f->type)||f->default_arguments||!f->parameters||f->parameters->has_defaults||
           f->parameters->ellipsis||f->body->body->items.size!=1)return false;
        const auto* t=f->type->canonical;
        if(t->kind!=TypeKind::Function||t->function_cv||t->variadic||!t->param_count||t->param_count>6||
           t->param_count!=f->parameters->parameters.size||!selector_type(t->element))return false;
        unsigned index=0;
        for(const auto* b=f->scope->bindings;b;b=b->next) {
            if(!step(f->body->body->location))return false;
            if(b->kind!=BindingKind::Parameter)continue;
            const auto* p=b->entity;
            if(index>=t->param_count||b->hidden||b->introduced_by_using||b->invisible||b->declared_in!=f->scope||
               !p||!p->name||p->kind!=EntityKind::Parameter||p->owner!=f->scope||p->name!=b->name||
               !binding_identity(b)||!selector_type(p->type)||selector_record(p->type)||pair_bool(p->type)||
               !same_type(p->type,t->params[index])||!row.parameters.insert(p).second)return false;
            const auto* decl=f->parameters->parameters[index++];
            const auto* n=decl&&decl->declarator?decl->declarator->name:nullptr;
            const auto* slot=graph_.names.find(f->scope,p->name);
            if(!n||!plain_name(n)||n->global||n->components.size!=1||n->last().identifier!=p->name||
               !slot||slot->value!=b||decl->default_argument||decl->explicit_object)return false;
        }
        const auto* stmt=f->body->body->items[0];
        if(index!=t->param_count||!stmt||stmt->kind!=StmtKind::Return||stmt->selection_init)return false;
        const auto* result=static_cast<const ValueStmt*>(stmt)->value;
        row.owner=f;
        if(!selector_term(row,result,0)||!same_type(arithmetic_operand_type(result),t->element))return false;
        // The analyzer can collapse several calls to a single demand.
        // Reconstruct that set independently from the selected expressions.
        auto pending=row.callees;
        for(auto* n=f->demands;n;n=n->next)
            if(!step(stmt->location)||!n->call||!pending.erase(n->function))return false;
        return pending.empty();
    }
    void prepare_selectors() {
        if(summaries_||grouped_observation_||allocation_role_||order_.empty())return;
        for(const auto* f:order_) {
            Selector row;
            if(selector_candidate(f,row))selectors_.emplace(f,std::move(row));
            if(exhausted_)return;
        }
        if(selectors_.empty())return;
        // Calls can only point to earlier, completely validated rows.
        // Root uses, constant evaluations and every outside definition
        // seed the live set. Propagate liveness in reverse definition order.
        std::unordered_set<const FunctionEntity*> live;
        const auto roots=[&](const DemandList* n) {
            for(;n;n=n->next) {
                if(!step(UINT32_MAX))return;
                if(selectors_.contains(n->function))live.insert(n->function);
            }
        };
        roots(graph_.root_demands);
        for(const auto* f:order_)if(!selectors_.contains(f))roots(f->demands);
        for(const auto& witness:graph_.constant_call_proofs)
            if(selectors_.contains(witness.function))live.insert(witness.function);
        if(exhausted_)return;
        for(auto i=order_.size();i;--i) {
            const auto* f=order_[i-1];
            const auto it=selectors_.find(f);
            if(it==selectors_.end())continue;
            const auto& row=it->second;
            if(live.contains(f)) {
                for(const auto* target:row.callees)live.insert(target);
                live_selectors_.emplace(f,std::move(it->second));
                selectors_.erase(f);
                continue;
            }
            out_.dormant_selectors.push_back(f);
            out_.selector_edges+=row.callees.size();
            out_.selector_calls+=row.calls;
            out_.selector_expressions+=row.expressions;
            out_.selector_initializers+=row.initializers;
        }
    }

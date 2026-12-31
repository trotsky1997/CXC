// SPDX-License-Identifier: Apache-2.0
// Bounded integral dispatch graphs. Each function has private by-value
// inputs and at most one exclusive, write-before-read output. The output
// cannot be retained or converted to an address. Calls forward it only at
// a tail return, never alongside another reference. The LowIR solver checks
// every field read, alias and return, including failure paths.
    struct IntegralFrame {
        const Entity* output=nullptr;
        std::unordered_set<const Entity*> values;
    };

    void prepare_integral_graph() {
        if(summaries_||grouped_observation_||pair_records_.empty()||enum_shapes_.empty()||
           order_.empty()||order_.size()>256)return;
        for(const auto* f:order_) {
            const auto* t=f->type->canonical;
            if(t->param_count<3||!enum_type(t->params[0])||!pair_bool(t->element))continue;
            const auto* last=t->params[t->param_count-1];
            if(!last||last->kind!=TypeKind::LValueReference||!last->element)continue;
            const auto* cls=pair_record(last->element);
            if(!cls||!pair_bool(cls->last_member->variable->type)||pair_record(t->params[1])!=cls)continue;
            out_.integral.record=cls;
            out_.integral.enumeration=t->params[0];
            return;
        }
    }

    bool integral_record(const Type* t) {
        return t&&pair_record(t)==out_.integral.record;
    }
    bool integral_enum(const Type* t) {
        return enum_type(t)&&same_type(t,out_.integral.enumeration);
    }
    bool integral_input(const Type* t) {
        return t&&!t->cv&&checked_type(t)&&t->target==target_model::Target::Linux&&
            (wide_unsigned(t)||pair_bool(t)||uint32(t)||integral_record(t)||integral_enum(t));
    }
    bool integral_output(const Type* t) {
        return t&&!t->cv&&t->kind==TypeKind::LValueReference&&t->element&&!t->element->cv&&
            checked_type(t)&&checked_type(t->element)&&(wide_unsigned(t->element)||integral_record(t->element));
    }
    bool integral_signature(const FunctionEntity* f) {
        if(!f||!f->scope||f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||
           !f->owner||f->owner->kind!=ScopeKind::Namespace||f->member||f->is_inline||f->templated||
           f->is_constexpr||f->is_consteval||f->is_operator||f->instantiated||f->denotes||
           f->default_arguments||!f->parameters||f->parameters->has_defaults||f->parameters->ellipsis||
           !explicit_abi_supported(f)||!checked_type(f->type)||!f->defined||!f->body||!f->body->body||
           f->body->try_block||f->body->ctor_initializer||f->body->reserved_call||
           !definitions_.contains(f)||definitions_.at(f).body!=f->body)return false;
        const auto* t=f->type->canonical;
        if(t->kind!=TypeKind::Function||t->variadic||!t->param_count||t->param_count>6||
           t->param_count!=f->parameters->parameters.size||!integral_input(t->element)||
           integral_enum(t->element))return false;
        for(uint32_t i=0;i<t->param_count;++i) {
            const auto* p=t->params[i];
            if(!integral_input(p)&&!(i+1==t->param_count&&pair_bool(t->element)&&integral_output(p)))
                return false;
        }
        return true;
    }

    bool integral_parameters(const FunctionEntity* f,IntegralFrame& frame) {
        const auto* t=f->type->canonical;
        uint32_t index=0;
        for(const auto* b=f->scope->bindings;b;b=b->next) {
            if(!step(f->body->body->location))return false;
            if(b->kind!=BindingKind::Parameter)continue;
            const auto* p=b->entity;
            if(index>=t->param_count||!p||!p->name||p->kind!=EntityKind::Parameter||
               p->owner!=f->scope||b->name!=p->name||b->declared_in!=f->scope||b->hidden||b->invisible||
               b->introduced_by_using||!binding_identity(b)||!same_type(p->type,t->params[index]))return false;
            const auto* decl=f->parameters->parameters[index++];
            const auto* n=decl&&decl->declarator?decl->declarator->name:nullptr;
            const auto* slot=graph_.names.find(f->scope,p->name);
            if(!n||!plain_name(n)||n->global||n->components.size!=1||n->last().identifier!=p->name||
               decl->default_argument||decl->explicit_object||!slot||slot->value!=b)return false;
            if(integral_output(p->type)) {
                if(frame.output)return false;
                frame.output=p;++out_.integral.outputs;
            } else {
                if(!frame.values.insert(p).second)return false;
                if(integral_record(p->type))++out_.object_lifetime_checks;
            }
            ++out_.integral.inputs;
        }
        return index==t->param_count;
    }

    bool integral_lvalue(const IntegralFrame& frame,const Expr* e,bool output,bool allow_readback) {
        if(!e||!e->facts||e->facts->category!=ValueCategory::LValue||!e->facts->type)return false;
        const bool member=e->kind==ExprKind::Member;
        const auto* base=member?static_cast<const MemberExpr*>(e)->base:e;
        const auto* p=named(base);
        if(!p||!base||!base->facts||base->facts->category!=ValueCategory::LValue)return false;
        if(p==frame.output) {
            if((!output&&!allow_readback)||!same_type(base->facts->type,p->type->element))return false;
        } else if(output||!frame.values.contains(p)||!same_type(base->facts->type,p->type))return false;
        ++out_.lookup_identity_checks;
        if(!member)return true;
        const auto& m=static_cast<const MemberExpr&>(*e);
        const auto* cls=out_.integral.record;
        if(!pair_node(base)||base->facts->conversion||m.op!=TokenKind::OP_DOT||
           !integral_record(base->facts->type)||!e->facts->entity||e->facts->entity->kind!=EntityKind::Variable)
            return false;
        const auto* v=static_cast<const VariableEntity*>(e->facts->entity);
        const auto* field=v->data_member;
        if(!field||field->variable!=v||v->owner!=cls->scope||
           (field!=cls->members&&field!=cls->last_member)||!same_type(v->type,e->facts->type))return false;
        ++out_.member_access_checks;
        return true;
    }

    static bool integral_ref(const Conversion* c) {
        return c&&c->form==ConversionForm::Reference&&!c->constructor&&!c->argument&&!c->after&&
            !c->ambiguous&&!c->temporary&&!c->function_lvalue&&!c->initializer_list&&!c->array_list&&
            c->target&&c->result&&c->initialization&&c->first==LvalueTransform::None&&
            c->second==ValueConversion::None&&c->c_array_extension==CArrayPointerExtension::None;
    }

    bool integral_forward(const IntegralFrame& frame,const Expr* e,const Type* formal) {
        if(!frame.output||!pair_node(e)||!integral_lvalue(frame,e,true,false))return false;
        const auto* c=e->facts->conversion;
        // Conversion records can be shared with the implicit assignment
        // receiver for this same record. Re-establish the direct, named
        // lvalue and exact target; never use that marker as a borrow proof.
        if(!integral_ref(c)||c->rvalue_reference||
           (c->implicit_object&&(named(e)!=frame.output||!integral_record(formal->element)))||
           !same_type(c->target,formal)||!same_type(c->result,formal->element)||
           !same_type(e->facts->type,formal->element))return false;
        ++out_.integral.forwarded;
        return true;
    }

    bool integral_copy(const IntegralFrame& frame,const Expr* e) {
        if(!pair_node(e)||!integral_record(e->facts->type)||!integral_lvalue(frame,e,false,false))return false;
        const auto* c=e->facts->conversion;
        if(!pair_standard(c)||!c->initialization||!c->constructor||!c->argument||
           c->first!=LvalueTransform::None||c->second!=ValueConversion::None||
           !integral_record(c->target)||!integral_record(c->result))return false;
        const auto* ctor=c->constructor;
        const auto* a=c->argument;
        if(!ctor->implicit||!ctor->constructor||!ctor->trivial||ctor->deleted||
           ctor->owner!=out_.integral.record->scope||a->form!=ConversionForm::Reference||a->temporary||
           a->ambiguous||a->constructor||a->argument||a->after||!a->result||!integral_record(a->result->unqualified))
            return false;
        ++out_.object_lifetime_checks;
        return true;
    }

    // All calls are direct and same-unit; no two arguments can designate
    // overlapping mutable storage. An output cannot be read by a sibling
    // argument or by the condition of a conditional call.
    bool integral_call(const IntegralFrame& frame,const Expr* e,unsigned depth,bool tail) {
        const auto& c=static_cast<const CallExpr&>(*e);
        if(e->facts->flags!=kDirectCall||e->facts->category!=ValueCategory::PRValue||
           !e->facts->entity||e->facts->entity->kind!=EntityKind::Function)return false;
        const auto* f=static_cast<const FunctionEntity*>(e->facts->entity);
        if(!integral_signature(f)||!pair_node(c.callee)||named(c.callee)!=f||
           !same_type(c.callee->facts->type,f->type)||c.callee->facts->conversion)return false;
        const auto* t=f->type->canonical;
        if(c.arguments.size!=t->param_count||!same_type(e->facts->type,t->element))return false;
        const bool output=integral_output(t->params[t->param_count-1]);
        if(output&&!tail)return false;
        for(uint32_t i=0;i<c.arguments.size;++i) {
            const auto* p=t->params[i];
            const auto* a=c.arguments[i];
            if(integral_output(p)) {
                if(!integral_forward(frame,a,p))return false;
            } else if(integral_record(p)) {
                if(!integral_copy(frame,a))return false;
            } else if(!integral_value(frame,a,depth+1,false,false)||
                      !same_type(arithmetic_operand_type(a),p))return false;
        }
        if(integral_record(t->element))++out_.object_lifetime_checks;
        ++out_.lookup_identity_checks;
        ++out_.runtime_call_checks;
        edges_.push_back({function_,f,e->location});
        out_.integral.calls.push_back({function_,f,e});
        return true;
    }

    bool integral_aggregate(const IntegralFrame& frame,const Expr* e,unsigned depth) {
        if(depth>64||e->kind!=ExprKind::FunctionalCast||!plain_prvalue(e)||!integral_record(e->facts->type))
            return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
        const auto* list=cast.braced;
        if(cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name||cast.compound_type||
           cast.aggregate||cast.arguments.size||!pair_node(list)||!plain_prvalue(list)||
           list->has_c_designators||list->designators||list->elements.size!=2||list->facts->conversion||
           !integral_record(list->facts->type))return false;
        const auto* field=out_.integral.record->members;
        for(const auto* a:list->elements) {
            if(!field||!integral_value(frame,a,depth+1,false,false)||
               !same_type(arithmetic_operand_type(a),field->variable->type))return false;
            field=field->next;
        }
        if(field)return false;
        ++out_.object_lifetime_checks;
        out_.integral.aggregates.push_back({function_,list});
        return true;
    }

    bool integral_scalar_conversion(const Expr* e,bool narrowing) {
        const auto* t=e->facts->type;
        const auto* c=e->facts->conversion;
        if(!pair_standard(c)||c->constructor||c->argument||!checked_type(c->target)||!checked_type(c->result)||
           c->first!=(e->facts->category==ValueCategory::LValue?
                       LvalueTransform::LvalueToRvalue:LvalueTransform::None)||
           !same_type(c->target->unqualified,c->result->unqualified))return false;
        const auto* r=c->result->unqualified;
        if(!integral_input(r)&&!mask_word(r))return false;
        if(c->second==ValueConversion::None)return same_type(t->unqualified,r);
        if(c->second!=ValueConversion::IntegralConversion)return false;
        if(narrowing)return wide_unsigned(t)&&uint32(r);
        if(int32(t))return e->kind==ExprKind::Literal&&e->facts->value<=INT32_MAX&&(mask_word(r)||uint32(r));
        return (uint32(t)||mask_word(t->unqualified))&&mask_word(r);
    }

    bool integral_binary(const IntegralFrame& frame,const BinaryExpr& b,unsigned depth,bool readback) {
        if(!plain_prvalue(&b)||!integral_value(frame,b.left,depth+1,false,readback)||
           !integral_value(frame,b.right,depth+1,false,readback))return false;
        const auto* left=arithmetic_operand_type(b.left);
        const auto* right=arithmetic_operand_type(b.right);
        const auto* type=b.facts->type;
        if(!left||!right||!type||!left->unqualified||!right->unqualified)return false;
        if(b.op==TokenKind::OP_LAND||b.op==TokenKind::OP_LOR)
            return pair_bool(type)&&pair_bool(left)&&pair_bool(right);
        const bool equal=b.op==TokenKind::OP_EQ||b.op==TokenKind::OP_NE;
        const bool cmp=equal||b.op==TokenKind::OP_LT||b.op==TokenKind::OP_LE||
                       b.op==TokenKind::OP_GT||b.op==TokenKind::OP_GE;
        if(integral_enum(left))return equal&&pair_bool(type)&&integral_enum(right)&&enumerator_value(b.right);
        if(!mask_word(left->unqualified))return false;
        if(b.op==TokenKind::OP_LSHIFT||b.op==TokenKind::OP_RSHIFT) {
            if(!uint32(right)||!wide_unsigned(type)||!wide_unsigned(left))return false;
        } else {
            if(!same_type(left->unqualified,right->unqualified))return false;
            if(cmp)return pair_bool(type);
            if(!mask_word(type)||!same_type(type,left->unqualified))return false;
            switch(b.op) {
            case TokenKind::OP_PLUS:case TokenKind::OP_MINUS:case TokenKind::OP_STAR:
            case TokenKind::OP_DIV:case TokenKind::OP_MOD:
            case TokenKind::OP_AMP:case TokenKind::OP_BOR:case TokenKind::OP_XOR:break;
            default:return false;
            }
        }
        // Rejoin every unsigned binary operation with its actual instruction,
        // including wrapping add/sub/mul and each guarded divisor or count.
        out_.integral.operations.push_back({function_,&b});
        return true;
    }

    bool integral_value(const IntegralFrame& frame,const Expr* e,unsigned depth,bool tail,bool readback,
                        bool narrowing=false) {
        if(depth>64||!pair_node(e)||!integral_scalar_conversion(e,narrowing))return false;
        const auto* t=e->facts->type;
        switch(e->kind) {
        case ExprKind::Literal:{
            const auto& l=static_cast<const LiteralExpr&>(*e);
            if(!plain_prvalue(e)||l.floating||l.imaginary||l.bit_int||l.has_string_value)return false;
            if(int32(t))return e->facts->value<=INT32_MAX;
            return uint32(t)?e->facts->value<=UINT32_MAX:mask_word(t);
        }
        case ExprKind::KeywordLiteral:{
            const auto k=static_cast<const KeywordLiteralExpr&>(*e).keyword;
            return plain_prvalue(e)&&pair_bool(t)&&(k==TokenKind::KW_TRUE||k==TokenKind::KW_FALSE);
        }
        case ExprKind::Id:
            if(enumerator_value(e))return integral_enum(t);
            if(private_masks_.contains(named(e)))
                return e->facts->category==ValueCategory::LValue&&same_type(named(e)->type,t);
            return integral_lvalue(frame,e,false,readback);
        case ExprKind::Member:return integral_lvalue(frame,e,false,readback);
        case ExprKind::Paren:{
            const auto* inner=static_cast<const ParenExpr*>(e)->inner;
            return plain_prvalue(e)&&integral_value(frame,inner,depth+1,false,readback)&&
                same_type(t,arithmetic_operand_type(inner));
        }
        case ExprKind::Unary:{
            const auto& u=static_cast<const UnaryExpr&>(*e);
            if(!plain_prvalue(e)||!integral_value(frame,u.operand,depth+1,false,readback)||
               !same_type(arithmetic_operand_type(u.operand),t))return false;
            return (u.op==TokenKind::OP_LNOT&&pair_bool(t))||(u.op==TokenKind::OP_COMPL&&mask_word(t));
        }
        case ExprKind::Binary:return integral_binary(frame,static_cast<const BinaryExpr&>(*e),depth,readback);
        case ExprKind::Conditional:{
            const auto& x=static_cast<const ConditionalExpr&>(*e);
            return plain_prvalue(e)&&integral_value(frame,x.condition,depth+1,false,readback)&&
                pair_bool(arithmetic_operand_type(x.condition))&&
                integral_value(frame,x.then_expr,depth+1,false,readback)&&
                integral_value(frame,x.else_expr,depth+1,false,readback)&&
                same_type(arithmetic_operand_type(x.then_expr),t)&&same_type(arithmetic_operand_type(x.else_expr),t);
        }
        case ExprKind::Cast:{
            const auto& cast=static_cast<const CastExpr&>(*e);
            if(!plain_prvalue(e)||cast.cast!=TokenKind::KW_STATIC_CAST||!uint32(t)||
               !integral_value(frame,cast.operand,depth+1,false,false,true)||
               !wide_unsigned(cast.operand->facts->type)||!same_type(arithmetic_operand_type(cast.operand),t))
                return false;
            out_.integral.operations.push_back({function_,e});
            return true;
        }
        case ExprKind::Call:return integral_call(frame,e,depth+1,tail);
        default:return false;
        }
    }

    bool integral_store(const IntegralFrame& frame,const Expr* e) {
        if(!frame.output||!e||!step(e->location)||!e->facts||e->kind!=ExprKind::Assign||
           e->facts->category!=ValueCategory::LValue||e->facts->conversion)return false;
        const auto& a=static_cast<const BinaryExpr&>(*e);
        if(a.op!=TokenKind::OP_ASS||!pair_node(a.left)||!integral_lvalue(frame,a.left,true,false)||
           !same_type(e->facts->type,a.left->facts->type))return false;
        ++out_.integral.assignments;
        ++out_.expressions;
        if(wide_unsigned(e->facts->type)) {
            return !e->facts->type->cv&&!e->facts->entity&&!e->facts->flags&&!a.left->facts->conversion&&
                integral_value(frame,a.right,1,false,false)&&same_type(arithmetic_operand_type(a.right),e->facts->type);
        }
        if(!integral_record(e->facts->type)||!e->facts->entity||e->facts->entity->kind!=EntityKind::Function||
           e->facts->flags!=(kOperatorCall|kDirectCall)||!pair_node(a.right)||!integral_record(a.right->facts->type))
            return false;
        const auto* fn=static_cast<const FunctionEntity*>(e->facts->entity);
        const auto* lhs=a.left->facts->conversion;
        const auto* rhs=a.right->facts->conversion;
        if(!fn->member||!fn->implicit||!fn->is_operator||fn->operator_token!=TokenKind::OP_ASS||
           !fn->trivial||fn->deleted||fn->owner!=out_.integral.record->scope||!integral_ref(lhs)||
           !integral_record(lhs->result)||!integral_ref(rhs)||!integral_record(rhs->result->unqualified))
            return false;
        if(a.right->kind==ExprKind::Id)
            return rhs->target->kind==TypeKind::LValueReference&&integral_lvalue(frame,a.right,false,false);
        if(rhs->target->kind!=TypeKind::RValueReference)return false;
        if(a.right->kind==ExprKind::Call)return integral_call(frame,a.right,1,false);
        return integral_aggregate(frame,a.right,1);
    }

    bool integral_local(IntegralFrame& frame,const Decl* declaration) {
        if(!declaration||declaration->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*declaration);
        if(d.attributes||d.decomposition||d.declarators.size!=1||frame.values.size()>=128)return false;
        const auto& i=d.declarators[0];
        const auto* b=i.declared;
        if(!i.declarator||!i.initializer||i.initializer->kind!=InitializerKind::Assign||
           !b||!b->entity||b->kind!=BindingKind::Variable||b->entity->kind!=EntityKind::Variable||
           !b->declared_in||b->declared_in->kind!=ScopeKind::Block||!binding_identity(b)||
           !enclosing_scope(function_->scope,b->declared_in)||b->entity->owner!=b->declared_in||
           !b->name||b->entity->name!=b->name||b->introduced_by_using||b->hidden||b->invisible)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* t=v->type;
        if(!checked_type(t)||t->cv!=kConst||v->member||v->is_static||v->is_extern||v->is_thread_local||
           v->is_constexpr||v->alignment_request||v->asm_gpr||v->throwing_initializer||v->constructor||
           graph_.symbol_attributes(v)||graph_.asm_label(v)||graph_.object_alias_index.find(v)!=PointerMap::kMissing||
           (!wide_unsigned(t)&&!uint32(t->unqualified)&&!pair_bool(t->unqualified)))return false;
        const auto* init=i.initializer->expression;
        return integral_value(frame,init,1,false,false)&&
            same_type(arithmetic_operand_type(init)->unqualified,t->unqualified)&&frame.values.insert(v).second;
    }

    bool integral_switch(IntegralFrame& frame,const ConditionalLoopStmt& s,unsigned depth,bool& returned) {
        const auto* test=s.condition.expression;
        if(!s.body||s.body->kind!=StmtKind::Compound||s.condition.declaration||
           !integral_value(frame,test,1,false,false)||!integral_enum(test->facts->type)||
           !named(test)||!frame.values.contains(named(test)))return false;
        const auto& block=*static_cast<const CompoundStmt*>(s.body);
        std::array<bool,256> labels{};
        bool has_default=false,active=false,done=false;
        ++out_.integral.switches;
        for(const auto* item:block.items) {
            if(!item||!step(s.location))return false;
            if(item->kind==StmtKind::Case||item->kind==StmtKind::Default) {
                // Adjacent case labels are represented as a chain. An arm
                // with statements must actually return before the next arm.
                if(active&&!done)return false;
                active=true;done=false;
                do {
                    if(!step(item->location))return false;
                    ++out_.statements;
                    if(item->kind==StmtKind::Default) {
                        if(has_default)return false;
                        has_default=true;
                    } else {
                        const auto& c=*static_cast<const CaseStmt*>(item);
                        if(c.range_end||c.converted_high||c.converted>255||labels[c.converted]||
                           !enumerator_value(c.value)||!integral_enum(c.value->facts->type)||
                           c.value->facts->value!=c.converted)return false;
                        labels[c.converted]=true;
                        ++out_.integral.cases;
                    }
                    item=LabelBody(*item);
                    if(!item)return false;
                }while(item->kind==StmtKind::Case||item->kind==StmtKind::Default);
            }
            if(!active||done||item->kind==StmtKind::Declaration||
               !integral_stmt(frame,item,depth+1,done))return false;
        }
        returned=has_default;
        return active&&done;
    }

    bool integral_stmt(IntegralFrame& frame,const Stmt* s,unsigned depth,bool& returned) {
        if(!s||depth>48||!step(s->location)||s->selection_init)return false;
        ++out_.statements;
        returned=false;
        switch(s->kind) {
        case StmtKind::Compound:{
            const auto& b=static_cast<const CompoundStmt&>(*s);
            for(auto* child:b.items)if(returned||!integral_stmt(frame,child,depth+1,returned))return false;
            return true;
        }
        case StmtKind::Declaration:
            return integral_local(frame,static_cast<const DeclarationStmt&>(*s).declaration);
        case StmtKind::Expression:
            return integral_store(frame,static_cast<const ExpressionStmt&>(*s).expression);
        case StmtKind::If:{
            const auto& i=static_cast<const IfStmt&>(*s);
            const auto* test=i.condition.expression;
            bool a=false,b=false;
            if(i.is_constexpr||i.consteval_kind!=IfStmt::Consteval::None||i.condition.declaration||
               !integral_value(frame,test,1,false,false)||!pair_bool(arithmetic_operand_type(test))||
               !integral_stmt(frame,i.then_branch,depth+1,a)||
               (i.else_branch&&!integral_stmt(frame,i.else_branch,depth+1,b)))return false;
            returned=a&&b;
            return true;
        }
        case StmtKind::Switch:
            return integral_switch(frame,static_cast<const ConditionalLoopStmt&>(*s),depth,returned);
        case StmtKind::Return:{
            const auto* e=static_cast<const ValueStmt&>(*s).value;
            if(!e||!e->facts)return false;
            if(integral_record(result_)) {
                if(!pair_node(e)||!pair_conversion(e,LvalueTransform::None,true)||
                   !integral_aggregate(frame,e,1))return false;
            } else if(!integral_value(frame,e,1,true,true)||!same_type(arithmetic_operand_type(e),result_))
                return false;
            ++out_.integral.returns;
            ++out_.returns;
            returned=true;
            return true;
        }
        default:return false;
        }
    }
    bool integral_body(const FunctionEntity* f,const Definition& d) {
        IntegralFrame frame;
        bool returns=false;
        if(!integral_signature(f)||d.body!=f->body||!integral_parameters(f,frame)||
           !integral_stmt(frame,d.body->body,0,returns)||!returns)return false;
        out_.integral.functions.push_back(f);
        return true;
    }

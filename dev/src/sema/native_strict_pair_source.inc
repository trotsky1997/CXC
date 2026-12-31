// SPDX-License-Identifier: Apache-2.0
// A whole-body check for trivial two-field values passed by value. No
// references, address formation, aggregate construction, representation
// operations or defaulted arguments. A parameter owns a fresh materialized
// copy. Projection of a returned object is confined to its full expression.
    struct PairFrame {
        const ClassEntity* cls=nullptr;
        std::array<const Entity*,3> parameters{};
        uint32_t count=0;
    };

    static bool pair_bool(const Type* t) {
        return t&&t->kind==TypeKind::Fundamental&&!t->cv&&t->fundamental==FundamentalType::Bool&&
            t->target==target_model::Target::Linux&&FundamentalTypeSize(t->fundamental,t->target)==1;
    }

    bool pair_signature(const FunctionEntity* f,const ClassEntity* cls) {
        if(!cls||!f||!f->scope||!f->owner||f->owner->kind!=ScopeKind::Namespace||
           !f->defined||!f->body||!f->body->body||f->body->ctor_initializer||f->body->try_block||
           f->body->reserved_call||f->member||f->templated||f->instantiated||f->is_constexpr||
           f->is_consteval||f->is_inline||f->is_operator||f->default_arguments||f->denotes||
           !f->parameters||f->parameters->has_defaults||f->parameters->ellipsis||
           !checked_type(f->type)||!explicit_abi_supported(f))return false;
        const auto* t=f->type->canonical;
        if(t->kind!=TypeKind::Function||t->variadic||!t->param_count||t->param_count>3||
           f->parameters->parameters.size!=t->param_count||!checked_type(t->element)||
           (!pair_bool(t->element)&&pair_record(t->element)!=cls))return false;
        for(uint32_t i=0;i<t->param_count;++i)if(pair_record(t->params[i])!=cls)return false;
        return true;
    }

    bool pair_bindings(const FunctionEntity* f,PairFrame& frame) {
        const auto* t=f->type->canonical;
        for(const auto* b=f->scope->bindings;b;b=b->next) {
            if(!step(f->body->body->location))return false;
            if(b->kind!=BindingKind::Parameter)continue;
            const auto* p=b->entity;
            if(frame.count>=t->param_count||!p||!p->name||p->kind!=EntityKind::Parameter||
               p->owner!=f->scope||b->name!=p->name||b->declared_in!=f->scope||
               b->introduced_by_using||b->hidden||b->invisible||!binding_identity(b))return false;
            const auto* decl=f->parameters->parameters[frame.count];
            const auto* n=decl&&decl->declarator?decl->declarator->name:nullptr;
            if(!n||!plain_name(n)||n->global||n->components.size!=1||n->last().identifier!=p->name||
               decl->default_argument||decl->explicit_object||!same_type(p->type,t->params[frame.count]))return false;
            const auto* slot=graph_.names.find(f->scope,p->name);
            if(!slot||slot->value!=b)return false;
            frame.parameters[frame.count++]=p;
        }
        if(frame.count!=t->param_count)return false;
        out_.object_lifetime_checks+=frame.count;
        return true;
    }

    // Check every node before inspecting kind-specific facts (including
    // operands otherwise omitted by a constant-folding implementation).
    bool pair_node(const Expr* e) {
        if(!e||!step(e->location)||!e->facts||!checked_type(e->facts->type)||
           e->facts->type->dependence==2||
           (e->facts->flags&(kOperatorCall|kCommuted|kReferenceCast|kBaseCast|kDerivedCast|kRuntimeCheck|
                              kRuntimeTypeEvaluation|kBitField|kUserConverted|kDependentUse|kValueDependentUse|
                              kUserLiteral|kRewrittenComparison)))return false;
        ++out_.expressions;
        return true;
    }

    static bool pair_standard(const Conversion* c) {
        return c&&c->form==ConversionForm::Standard&&!c->ambiguous&&!c->function_lvalue&&
            !c->implicit_object&&!c->temporary&&!c->initializer_list&&!c->array_list&&!c->after&&
            !c->qualification&&c->c_array_extension==CArrayPointerExtension::None;
    }

    bool pair_conversion(const Expr* e,LvalueTransform first,bool init) {
        const auto* c=e->facts->conversion;
        return pair_standard(c)&&!c->constructor&&!c->argument&&c->initialization==init&&c->first==first&&
            c->second==ValueConversion::None&&same_type(c->result,e->facts->type)&&same_type(c->target,c->result);
    }

    bool pair_parameter(const PairFrame& frame,const Expr* e,bool copy,bool returning) {
        if(!pair_node(e)||e->kind!=ExprKind::Id||pair_record(e->facts->type)!=frame.cls||
           e->facts->category!=(returning?ValueCategory::XValue:ValueCategory::LValue))return false;
        const auto* p=named(e);
        bool found=false;
        for(uint32_t i=0;i<frame.count;++i)found|=frame.parameters[i]==p;
        if(!found||!same_type(p->type,e->facts->type))return false;
        ++out_.lookup_identity_checks;
        const auto* c=e->facts->conversion;
        if(!copy)return !c;
        if(!pair_standard(c)||!c->initialization||!c->constructor||!c->argument||
           c->first!=LvalueTransform::None||c->second!=ValueConversion::None||
           !same_type(c->target,p->type)||!same_type(c->result,p->type))return false;
        const auto* ctor=c->constructor;
        const auto* a=c->argument;
        return ctor->implicit&&ctor->constructor&&ctor->trivial&&!ctor->deleted&&ctor->owner==frame.cls->scope&&
            a->form==ConversionForm::Reference&&!a->temporary&&!a->ambiguous&&!a->constructor&&!a->argument&&
            !a->after&&a->result&&a->result->unqualified&&same_type(a->result->unqualified,p->type);
    }

    bool pair_call(const PairFrame& frame,const Expr* e,bool record,bool returning) {
        if(!pair_node(e)||e->kind!=ExprKind::Call||!(e->facts->flags&kDirectCall)||
           e->facts->category!=ValueCategory::PRValue||!e->facts->entity||
           e->facts->entity->kind!=EntityKind::Function)return false;
        const auto* target=static_cast<const FunctionEntity*>(e->facts->entity);
        const auto& call=static_cast<const CallExpr&>(*e);
        if(!pair_node(call.callee)||named(call.callee)!=target||!definitions_.contains(target)||
           !same_type(call.callee->facts->type,target->type)||!pair_signature(target,frame.cls)||
           definitions_.at(target).body!=target->body)return false;
        const auto* t=target->type->canonical;
        if(call.arguments.size!=t->param_count||!same_type(t->element,e->facts->type)||
           (record?pair_record(t->element)!=frame.cls:!pair_bool(t->element)))return false;
        if(returning||!record) {
            if(!pair_conversion(e,LvalueTransform::None,returning))return false;
        } else if(e->facts->conversion)return false;
        for(const auto* a:call.arguments)if(!pair_parameter(frame,a,true,false))return false;
        ++out_.runtime_call_checks;
        ++out_.object_call_checks;
        ++out_.lookup_identity_checks;
        out_.object_lifetime_checks+=call.arguments.size+(record?1:0);
        edges_.push_back({function_,target,e->location});
        out_.pair_calls.push_back({function_,target,e->location});
        return true;
    }

    bool pair_member(const PairFrame& frame,const Expr* e,bool write,bool init) {
        if(!pair_node(e)||e->kind!=ExprKind::Member||!e->facts->entity||
           e->facts->entity->kind!=EntityKind::Variable)return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        if(m.op!=TokenKind::OP_DOT||!m.base)return false;
        const auto* v=static_cast<const VariableEntity*>(e->facts->entity);
        const auto* part=v->data_member;
        if(!part||part->variable!=v||part->ordinal>1||v->owner!=frame.cls->scope||
           part!=(part->ordinal?frame.cls->last_member:frame.cls->members)||
           !same_type(v->type,e->facts->type))return false;
        if(m.base->kind==ExprKind::Call) {
            if(write||e->facts->category!=ValueCategory::XValue||!pair_call(frame,m.base,true,false))return false;
        } else if(e->facts->category!=ValueCategory::LValue||!pair_parameter(frame,m.base,false,false))return false;
        ++out_.member_access_checks;
        return write?!e->facts->conversion:pair_conversion(e,LvalueTransform::LvalueToRvalue,init);
    }

    bool pair_mask_operand(const Expr* e) {
        if(!pair_node(e)||!wide_unsigned(e->facts->type))return false;
        if(e->kind==ExprKind::Unary) {
            const auto& u=static_cast<const UnaryExpr&>(*e);
            if(u.op!=TokenKind::OP_COMPL||!plain_prvalue(e)||
               !pair_conversion(e,LvalueTransform::None,false)||!pair_node(u.operand))return false;
            e=u.operand;
        }
        const auto* v=named(e);
        return v&&private_masks_.contains(v)&&constant_read(e,v)&&
            !e->facts->conversion->initialization&&wide_unsigned(arithmetic_operand_type(e));
    }

    bool pair_word_operand(const PairFrame& frame,const Expr* e) {
        if(!e||!e->facts||!wide_unsigned(e->facts->type)||e->facts->type->cv)return false;
        if(e->kind==ExprKind::Member)return pair_member(frame,e,false,false);
        if(!pair_node(e)||e->kind!=ExprKind::Paren||!plain_prvalue(e)||
           !pair_conversion(e,LvalueTransform::None,false))return false;
        const auto* inner=static_cast<const ParenExpr*>(e)->inner;
        if(!pair_node(inner)||inner->kind!=ExprKind::Binary||!plain_prvalue(inner)||
           !same_type(e->facts->type,inner->facts->type)||!pair_conversion(inner,LvalueTransform::None,false))
            return false;
        const auto& op=static_cast<const BinaryExpr&>(*inner);
        return op.op==TokenKind::OP_AMP&&pair_member(frame,op.left,false,false)&&
            same_type(e->facts->type,op.left->facts->type)&&pair_mask_operand(op.right);
    }

    bool pair_comparison(const PairFrame& frame,const Expr* e,bool init) {
        if(!pair_node(e)||!plain_prvalue(e)||e->kind!=ExprKind::Binary||!pair_bool(e->facts->type)||
           !pair_conversion(e,LvalueTransform::None,init))return false;
        const auto& b=static_cast<const BinaryExpr&>(*e);
        if((b.op!=TokenKind::OP_EQ&&b.op!=TokenKind::OP_NE)||!pair_word_operand(frame,b.left)||!b.right)
            return false;
        if(b.right->kind==ExprKind::Id)return pair_mask_operand(b.right);
        if(!pair_node(b.right)||!plain_prvalue(b.right)||
           b.right->kind!=ExprKind::Literal||!int32(b.right->facts->type)||b.right->facts->value>INT32_MAX)return false;
        const auto& l=static_cast<const LiteralExpr&>(*b.right);
        const auto* c=l.facts->conversion;
        return !l.floating&&!l.imaginary&&!l.bit_int&&!l.has_string_value&&pair_standard(c)&&
            !c->constructor&&!c->argument&&!c->initialization&&c->first==LvalueTransform::None&&
            c->second==ValueConversion::IntegralConversion&&same_type(c->result,b.left->facts->type)&&
            same_type(c->target,c->result);
    }

    // Each condition is pure. Keep evaluation order and short circuiting
    // in the actual LowIR CFG, with a bounded independent source walk.
    bool pair_truth(const PairFrame& frame,const Expr* root) {
        std::vector<const Expr*> pending{root};
        unsigned nodes=0;
        while(!pending.empty()) {
            const auto* e=pending.back();
            pending.pop_back();
            if(++nodes>63||!e||!e->facts||!pair_bool(e->facts->type))return false;
            const bool init=e==root;
            if(e->kind==ExprKind::Call) {
                if(!pair_call(frame,e,false,init))return false;
                continue;
            }
            if(e->kind==ExprKind::Member) {
                if(!pair_member(frame,e,false,init))return false;
                continue;
            }
            if(e->kind==ExprKind::Binary) {
                const auto& b=static_cast<const BinaryExpr&>(*e);
                if(b.op==TokenKind::OP_LAND||b.op==TokenKind::OP_LOR) {
                    pending.push_back(b.right);pending.push_back(b.left);
                } else {
                    if(!pair_comparison(frame,e,init))return false;
                    continue;
                }
            } else if(e->kind==ExprKind::Unary) {
                const auto& u=static_cast<const UnaryExpr&>(*e);
                if(u.op!=TokenKind::OP_LNOT)return false;
                pending.push_back(u.operand);
            } else if(e->kind==ExprKind::Paren)pending.push_back(static_cast<const ParenExpr*>(e)->inner);
            else return false;
            if(!pair_node(e)||!plain_prvalue(e)||!pair_conversion(e,LvalueTransform::None,init))return false;
        }
        return true;
    }

    bool pair_store(const PairFrame& frame,const Expr* e) {
        if(!pair_node(e)||e->kind!=ExprKind::Assign||e->facts->conversion||
           e->facts->category!=ValueCategory::LValue)return false;
        const auto& a=static_cast<const BinaryExpr&>(*e);
        if(a.op==TokenKind::OP_XORASS)
            return wide_unsigned(e->facts->type)&&!e->facts->type->cv&&
                same_type(e->facts->target,e->facts->type)&&pair_member(frame,a.left,true,false)&&
                same_type(a.left->facts->type,e->facts->type)&&pair_mask_operand(a.right);
        if(a.op!=TokenKind::OP_ASS||!pair_bool(e->facts->type)||!pair_member(frame,a.left,true,false)||
           !same_type(a.left->facts->type,e->facts->type)||!pair_node(a.right)||
           !plain_prvalue(a.right)||a.right->kind!=ExprKind::KeywordLiteral||
           !pair_bool(a.right->facts->type)||!pair_conversion(a.right,LvalueTransform::None,true))return false;
        const auto token=static_cast<const KeywordLiteralExpr&>(*a.right).keyword;
        return token==TokenKind::KW_TRUE||token==TokenKind::KW_FALSE;
    }

    bool pair_body(const FunctionEntity* f,const Definition& def,const ClassEntity* cls) {
        PairFrame frame{cls};
        if(!pair_signature(f,cls)||def.body!=f->body||!pair_bindings(f,frame))return false;
        const auto& items=f->body->body->items;
        if(!items.size||items.size>2||!step(def.loc))return false;
        ++out_.statements;
        if(items.size==2) {
            const auto* s=items[0];
            if(!s||s->kind!=StmtKind::Expression||!step(s->location)||
               !pair_store(frame,static_cast<const ExpressionStmt*>(s)->expression))return false;
            ++out_.statements;
        }
        const auto* last=items[items.size-1];
        if(!last||last->kind!=StmtKind::Return||!step(last->location))return false;
        const auto* e=static_cast<const ValueStmt*>(last)->value;
        if(!e||!e->facts||!same_type(e->facts->type,result_))return false;
        ++out_.statements;
        ++out_.returns;
        if(pair_bool(result_))return pair_truth(frame,e);
        if(e->kind==ExprKind::Call)return pair_call(frame,e,true,true);
        return pair_parameter(frame,e,true,true);
    }

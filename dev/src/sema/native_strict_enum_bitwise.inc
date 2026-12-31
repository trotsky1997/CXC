// SPDX-License-Identifier: Apache-2.0
// Formation of closed, constexpr bitwise operations on a checked scoped
// byte enum. Runtime and address demands still fail the deferred operation
// audit. No emitted function is discharged by this rule.
    bool enum_bit_argument(const Expr* e,const FunctionEntity* f,const Type* type,uint32_t i) {
        const auto* decl=f->parameters->parameters[i]->declarator;
        const auto* name=decl?decl->name:nullptr;
        e=bare(e);
        const auto* p=named(e);
        if(!plain_name(name)||name->global||name->components.size!=1||!p||p->kind!=EntityKind::Parameter||
           p->owner!=f->scope||p->name!=name->last().identifier||!unqualified_id(e,p->name)||
           e->facts->category!=ValueCategory::LValue||!same_type(e->facts->type,type)||
           !same_type(p->type,f->type->canonical->params[i]))return false;
        const auto* slot=graph_.names.find(f->scope,p->name);
        return slot&&slot->value&&slot->value->entity==p&&slot->value->declared_in==f->scope;
    }
    static bool enum_bit_value(const Expr* e) {
        return e&&e->facts&&e->facts->category==ValueCategory::PRValue&&!e->facts->entity&&
            !(e->facts->flags&(kOperatorCall|kCommuted|kReferenceCast|kBaseCast|kDerivedCast|kRuntimeCheck|
                              kRuntimeTypeEvaluation|kBitField));
    }
    static const Expr* enum_bit_cast(const Expr* e) {
        if(!enum_bit_value(e)||e->kind!=ExprKind::Cast)return nullptr;
        const auto& c=static_cast<const CastExpr&>(*e);
        return c.cast==TokenKind::KW_STATIC_CAST&&c.type?bare(c.operand):nullptr;
    }
    bool enum_bit_operation(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        if(!f||!f->is_operator||f->member||!f->is_constexpr||!owner||owner->kind!=ScopeKind::Namespace||
           f->owner!=owner||f->c_linkage||!byte_definition(d,f)||d.body.body->items.size!=1)return false;
        TokenKind op=f->operator_token;
        bool compound=false;
        switch(op) {
        case TokenKind::OP_BORASS:op=TokenKind::OP_BOR;compound=true;break;
        case TokenKind::OP_BANDASS:op=TokenKind::OP_AMP;compound=true;break;
        case TokenKind::OP_XORASS:op=TokenKind::OP_XOR;compound=true;break;
        case TokenKind::OP_BOR:case TokenKind::OP_AMP:case TokenKind::OP_XOR:case TokenKind::OP_COMPL:break;
        default:return false;
        }
        const bool unary=op==TokenKind::OP_COMPL;
        const auto* sig=f->type->canonical;
        if(sig->param_count!=(unary?1u:2u)||!same_type(sig->params[0],sig->element))return false;
        const auto* result=sig->element;
        if(compound&&result->kind!=TypeKind::LValueReference)return false;
        const auto* type=compound?result->element:result;
        if(!enum_type(type)||type->entity->owner!=owner||(!unary&&!same_type(sig->params[1],type)))return false;
        const auto* stmt=d.body.body->items[0];
        if(!step(d.location)||!stmt||stmt->kind!=StmtKind::Return)return false;
        const auto* e=bare(static_cast<const ValueStmt*>(stmt)->value);
        if(!e||!e->facts||!same_type(e->facts->type,type))return false;
        if(compound) {
            const auto* assign=expected_binary(e,TokenKind::OP_ASS,ExprKind::Assign);
            if(!assign||e->facts->category!=ValueCategory::LValue||(e->facts->flags&kOperatorCall)||
               !enum_bit_argument(assign->left,f,type,0))return false;
            const auto* rhs=expected_binary(bare(assign->right),op);
            if(!rhs||!rhs->facts||!(rhs->facts->flags&kOperatorCall)||(rhs->facts->flags&kCommuted)||
               !same_type(rhs->facts->type,type)||rhs->facts->category!=ValueCategory::PRValue||
               !rhs->facts->entity||rhs->facts->entity->kind!=EntityKind::Function||
               !enum_bit_argument(rhs->left,f,type,0)||!enum_bit_argument(rhs->right,f,type,1))return false;
            const auto* callee=static_cast<const FunctionEntity*>(rhs->facts->entity);
            if(!deferred_byte_operations_.contains(callee)||!callee->is_operator||callee->owner!=owner||
               callee->operator_token!=op||!same_type(callee->type->canonical->element,type))return false;
        } else {
            const auto* value=enum_bit_cast(e);
            if(!enum_bit_value(value)||!uint32(value->facts->type))return false;
            const auto argument=[&](const Expr* arg,uint32_t i) {
                arg=bare(arg);
                const auto* raw=enum_bit_cast(arg);
                return raw&&same_type(arg->facts->type,value->facts->type)&&enum_bit_argument(raw,f,type,i);
            };
            if(unary) {
                if(value->kind!=ExprKind::Unary)return false;
                const auto& u=static_cast<const UnaryExpr&>(*value);
                if(u.op!=op||!argument(u.operand,0))return false;
            } else {
                const auto* b=expected_binary(value,op);
                if(!b||!argument(b->left,0)||!argument(b->right,1))return false;
            }
        }
        if(!deferred_byte_operations_.insert(f).second)return false;
        ++out_.enum_bitwise_declaration_checks;
        return true;
    }

// SPDX-License-Identifier: Apache-2.0
// Dependent expressions, with identifiers tied to checked parameters,
// fields, or prior method declarations. Reject any unchecked path.
    using LoanId=const Identifier*;
    struct LoanMethod {
        const FunctionEntity* fn;
        LoanId a=nullptr,b=nullptr,c=nullptr;
    };
    static bool loan_compare(const Expr* e,LoanId x,TokenKind op,LoanId y) {
        const auto* cmp=iterator_binary(bare(e),op);
        return cmp&&iterator_id(cmp->left,x)&&iterator_id(cmp->right,y);
    }
    static const CallExpr* loan_call(const Expr* e,unsigned arity) {
        const auto* c=e&&!e->facts&&!e->adl_only&&e->kind==ExprKind::Call?static_cast<const CallExpr*>(e):nullptr;
        return c&&c->arguments.size==arity?c:nullptr;
    }
    static bool loan_invocation(const Expr* e,LoanId target,LoanId a,LoanId b=nullptr,LoanId c=nullptr) {
        const auto* fn=loan_call(e,c?3:b?2:1);
        return fn&&iterator_id(fn->callee,target)&&iterator_id(fn->arguments[0],a)&&
            (!b||iterator_id(fn->arguments[1],b))&&(!c||iterator_id(fn->arguments[2],c));
    }
    static const ConditionalExpr* loan_cond(const Expr* e) {
        return e&&!e->facts&&e->kind==ExprKind::Conditional?static_cast<const ConditionalExpr*>(e):nullptr;
    }
    static const Expr* loan_assign(const Stmt* s,LoanId output) {
        const auto* x=iterator_binary(iterator_statement(s),TokenKind::OP_ASS,ExprKind::Assign);
        return x&&iterator_id(x->left,output)?x->right:nullptr;
    }
    const Expr* loan_guard(const Stmt* s,const FunctionEntity* f,bool trap=false) {
        const auto* i=s&&s->kind==StmtKind::If?static_cast<const IfStmt*>(s):nullptr;
        if(!i||i->else_branch||i->is_constexpr||i->constexpr_value||i->consteval_kind!=IfStmt::Consteval::None||
           i->condition.declaration||!i->then_branch)return nullptr;
        if(trap) {
            if(!iterator_trap(i->then_branch,f->scope->children,loan_.primary->templ->definition_ordinal))return nullptr;
        }else if(!inert_bool_literal(inert_return(i->then_branch),false))return nullptr;
        return i->condition.expression;
    }
    bool loan_boundary(const Expr* e,bool last) {
        using K=TokenKind;
        const auto* sub=e&&!e->facts&&e->kind==ExprKind::Subscript?static_cast<const SubscriptExpr*>(e):nullptr;
        if(!sub||sub->extended_subscript||!sub->multi_arguments.empty())return false;
        const auto* base=bare(sub->base);
        if(!base||base->kind!=ExprKind::Unary||base->facts)return false;
        const auto& obj=static_cast<const UnaryExpr&>(*base);
        if(obj.op!=K::OP_STAR||obj.alternative||!view_keyword(obj.operand,K::KW_THIS))return false;
        return last?extent_test(sub->index,loan_.count,K::OP_MINUS,"1"):iterator_literal(sub->index,"0");
    }
    // A null pointer may be used only with a zero count. Count is
    // bounded by PTRDIFF_MAX / sizeof(T) and an optional fixed extent.
    bool loan_valid(const Expr* e,const LoanMethod& m) {
        using K=TokenKind;
        const auto* all=iterator_binary(e,K::OP_LAND);
        const auto* left=all?iterator_binary(all->left,K::OP_LAND):nullptr;
        const auto* live=left?iterator_binary(bare(left->right),K::OP_LOR):nullptr;
        const auto* width=all?iterator_binary(bare(all->right),K::OP_LOR):nullptr;
        const auto* pointer=live?iterator_binary(live->right,K::OP_NE):nullptr;
        return pointer&&width&&loan_compare(left->left,m.b,K::OP_LE,loan_.max)&&
            extent_test(live->left,m.b,K::OP_EQ,"0")&&iterator_id(pointer->left,m.a)&&
            view_keyword(pointer->right,K::KW_NULLPTR)&&
            loan_compare(width->left,loan_.size->name,K::OP_EQ,loan_.sentinel)&&
            loan_compare(width->right,m.b,K::OP_EQ,loan_.size->name);
    }
    static const FunctionalCastExpr* loan_cast(const Expr* e) {
        const auto* x=e&&!e->facts&&!e->adl_only&&e->kind==ExprKind::FunctionalCast?
            static_cast<const FunctionalCastExpr*>(e):nullptr;
        return x&&!x->compound_type&&!x->compound_storage&&!x->compound_static&&!x->compound_static_copy&&
            !x->aggregate&&!x->braced&&x->type.size==1&&x->type[0].kind==DeclSpecKind::Name&&
            x->arguments.size==2?x:nullptr;
    }
    const FunctionalCastExpr* loan_build(const Expr* e) {
        const auto* x=loan_cast(e);
        return x&&loan_.dynamic&&loan_dynamic(x->type[0].name,loan_.dynamic->type,loan_.item,false)?x:nullptr;
    }
    LoanId loan_local(const Stmt* stmt,const FunctionEntity* f,LoanId first) {
        const auto* d=static_cast<const SimpleDecl*>(iterator_declaration(stmt,DeclKind::Simple));
        if(!d||d->decomposition||d->attributes||d->declarators.size!=1||d->specifiers.size!=(first?2u:1u))return nullptr;
        const auto& init=d->declarators[0];
        const auto* b=init.declared;
        if(!iterator_name(init.declarator,false)||!b||b->kind!=BindingKind::Variable||
           !b->entity||b->entity->kind!=EntityKind::Variable||b->declared_in!=f->scope->children||
           !expected_param_name(init.declarator->name,b->name)||!loan_free_name(b->name)||
           graph_.names.find(f->scope,b->name)||!checked_type(b->type))return nullptr;
        // The result object is a deferred template-id, not a concrete
        // scalar. Prove its local binding without classifying it as one.
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* slot=graph_.names.find(f->scope->children,b->name);
        if(!slot||slot->value!=b||slot->type||v->name!=b->name||!same_type(v->type,b->type)||
           v->owner!=b->declared_in||v->is_static||v->is_extern||v->is_thread_local||v->is_constexpr||
           v->member||v->structured_binding||v->constructor||v->alignment_request||v->c_scope_cleanup)return nullptr;
        if(!first) {
            if(init.initializer||d->specifiers[0].kind!=DeclSpecKind::Name||
               !loan_dynamic(d->specifiers[0].name,b->type,loan_.item,false))return nullptr;
        }else {
            const auto* x=init.initializer;
            if(!search_word(d->specifiers[0],TokenKind::KW_CONST)||!view_named(d->specifiers[1],loan_.width)||
               b->type->cv!=kConst||!same_type(b->type->unqualified,loan_.size->value_type)||
               !x||x->kind!=InitializerKind::Assign||!x->arguments.empty()||
               !loan_compare(x->expression,loan_.count,TokenKind::OP_MINUS,first))return nullptr;
        }
        return b->name;
    }
    // Check the subtraction before the remaining-count test, both before
    // the sole output assignment. No expression may touch the output on
    // a failed guard.
    bool loan_slice(const LoanMethod& m) {
        using K=TokenKind;
        const auto& s=m.fn->body->body->items;
        if(s.size!=5||!loan_compare(loan_guard(s[0],m.fn),m.a,K::OP_GT,loan_.count))return false;
        const auto* remaining=loan_local(s[1],m.fn,m.a);
        const auto* both=iterator_binary(loan_guard(s[2],m.fn),K::OP_LAND);
        if(!remaining||!both||!loan_compare(both->left,m.b,K::OP_NE,loan_.sentinel)||
           !loan_compare(both->right,m.b,K::OP_GT,remaining))return false;
        const auto* build=loan_build(loan_assign(s[3],m.c));
        const auto* sel=build?loan_cond(build->arguments[1]):nullptr;
        return sel&&loan_invocation(build->arguments[0],loan_.advance,m.a)&&
            loan_compare(sel->condition,m.b,K::OP_EQ,loan_.sentinel)&&iterator_id(sel->then_expr,remaining)&&
            iterator_id(sel->else_expr,m.b)&&inert_bool_literal(inert_return(s[4]),true);
    }
    bool loan_body(const LoanMethod& m,unsigned i) {
        using K=TokenKind;
        const auto* f=m.fn;
        const auto& s=f->body->body->items;
        if(s.empty())return false;
        const auto* e=inert_return(s[s.size-1]);
        if(i==38)return s.size==2&&loan_compare(loan_guard(s[0],f,true),m.a,K::OP_GE,loan_.count)&&
            extent_operand_at(e,loan_.ptr,m.a);
        if(i==41) {
            if(s.size!=3||!loan_invocation(extent_negation(loan_guard(s[0],f)),loan_.valid,m.a,m.b))return false;
            const auto* x=loan_cast(loan_assign(s[1],m.c));
            return x&&view_named(x->type[0],loan_.primary->name)&&iterator_id(x->arguments[0],m.a)&&
                iterator_id(x->arguments[1],m.b)&&inert_bool_literal(e,true);
        }
        if(i==42)return s.size==3&&loan_compare(loan_guard(s[0],f),m.a,K::OP_GE,loan_.count)&&
            loan_invocation(loan_assign(s[1],m.b),loan_.advance,m.a)&&inert_bool_literal(e,true);
        if(i==43)return loan_slice(m);
        if(i==44) {
            if(s.size!=3)return false;
            const auto* out=loan_local(s[0],f,nullptr);
            return out&&loan_invocation(extent_negation(loan_guard(s[1],f,true)),loan_.try_slice,m.a,m.b,out)&&
                iterator_id(e,out);
        }
        if(i==45||i==46) {
            if(s.size!=2||!loan_compare(loan_guard(s[0],f,true),m.a,K::OP_GT,loan_.count))return false;
            const auto* build=loan_build(e);
            if(!build||!iterator_id(build->arguments[1],m.a))return false;
            if(i==45)return iterator_id(build->arguments[0],loan_.ptr);
            const auto* end=loan_call(build->arguments[0],1);
            return end&&iterator_id(end->callee,loan_.advance)&&loan_compare(end->arguments[0],loan_.count,K::OP_MINUS,m.a);
        }
        if(s.size!=1)return false;
        if(i==8)return loan_valid(e,m);
        if(i==9) {
            const auto* q=loan_cond(e);
            return q&&extent_test(q->condition,m.a,K::OP_EQ,"0")&&iterator_id(q->then_expr,loan_.ptr)&&
                loan_compare(q->else_expr,loan_.ptr,K::OP_PLUS,m.a);
        }
        if(i==32||i==36)return iterator_id(e,loan_.ptr);
        if(i==33)return iterator_id(e,loan_.count);
        if(i==34) {
            const auto* times=iterator_binary(e,K::OP_STAR);
            return times&&iterator_id(times->left,loan_.count)&&loan_sizeof(times->right,loan_.item->name);
        }
        if(i==35)return extent_test(e,loan_.count,K::OP_EQ,"0");
        if(i==37)return loan_invocation(e,loan_.advance,loan_.count);
        return (i==39||i==40)&&loan_boundary(e,i==40);
    }

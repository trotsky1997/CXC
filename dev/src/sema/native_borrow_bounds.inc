// SPDX-License-Identifier: Apache-2.0
// Private to BorrowFacts. Require two terminating returns. No mutation or
// other statement can intervene between the checked comparison and use.
    static const syntax::Expr* returned(const syntax::Stmt* stmt) {
        using namespace syntax;
        if(stmt&&stmt->kind==StmtKind::Compound) {
            const auto& block=static_cast<const CompoundStmt&>(*stmt);
            if(block.items.size!=1)return nullptr;
            stmt=block.items[0];
        }
        return stmt&&stmt->kind==StmtKind::Return?static_cast<const ValueStmt*>(stmt)->value:nullptr;
    }
    static bool fallback(const syntax::Expr* expr) {
        using namespace syntax;
        if(!expr||!expr->facts||expr->facts->flags&(kUserConverted|kUserLiteral|kOperatorCall))return false;
        if(expr->kind==ExprKind::Literal||expr->kind==ExprKind::KeywordLiteral)return true;
        if(expr->kind!=ExprKind::Unary)return false;
        const auto& neg=static_cast<const UnaryExpr&>(*expr);
        uint64_t n=0;
        return neg.op==TokenKind::OP_MINUS&&integer(neg.operand,n);
    }
    static const syntax::BinaryExpr* builtin_test(const syntax::Expr* expr) {
        if(!expr||expr->kind!=syntax::ExprKind::Binary||!expr->facts||
           expr->facts->flags&(kDirectCall|kOperatorCall|kUserConverted))return nullptr;
        return static_cast<const syntax::BinaryExpr*>(expr);
    }
    static bool same_index(const syntax::Expr* operand,const Entity* parameter) {
        return operand&&operand->kind==syntax::ExprKind::Id&&operand->facts&&
            operand->facts->entity==parameter&&!(operand->facts->flags&kUserConverted);
    }
    static bool size_of_view(const syntax::Expr* expr,const Entity* view,const ClassEntity* cls) {
        using namespace syntax;
        if(!expr||expr->kind!=ExprKind::Call||!expr->facts||!(expr->facts->flags&kDirectCall))return false;
        const auto& call=static_cast<const CallExpr&>(*expr);
        const auto* fn=function(expr->facts->entity);
        if(!fn||fn->owner!=cls->scope||!named(fn,"size")||!call.arguments.empty()||
           !call.callee||call.callee->kind!=ExprKind::Member)return false;
        const auto& callee=static_cast<const MemberExpr&>(*call.callee);
        return callee.op==TokenKind::OP_DOT&&variable(callee.base)==view;
    }
    bool checked_return(const syntax::CompoundStmt& block,const syntax::IfStmt& test) {
        using namespace syntax;
        const auto n=block.items.size;
        const bool both=test.else_branch!=nullptr;
        if(test.is_constexpr||test.consteval_kind!=IfStmt::Consteval::None||test.condition.declaration||
           (both?block.items[n-1]!=&test:(n<2||block.items[n-2]!=&test))||
           current_->type->canonical->element->kind!=TypeKind::Fundamental)
            return unknown("control-flow",test.location);
        const auto* yes=returned(test.then_branch);
        const auto* no=returned(both?test.else_branch:block.items[n-1]);
        const bool inside=yes&&yes->kind==ExprKind::Subscript;
        const auto* access=inside?yes:no;
        const auto* upper=builtin_test(test.condition.expression);
        if(!upper||!access||access->kind!=ExprKind::Subscript||!fallback(inside?no:yes))
            return unknown("control-flow",test.location);
        const auto& sub=static_cast<const SubscriptExpr&>(*access);
        const auto* index=sub.index&&sub.index->facts?sub.index->facts->entity:nullptr;
        const auto* view=variable(sub.base);
        const auto state=views_.find(view);
        IntegralKind input{};
        if(!index||index->kind!=EntityKind::Parameter||!id(index)||!same_index(sub.index,index)||
           !index->type||index->type->canonical->kind!=TypeKind::Fundamental||
           index->type->canonical->cv&kVolatile||!IntegralKindOf(index->type->canonical,input)||
           !input.bits||input.bits>64||input.is_bool||state==views_.end()||!state->second.active)
            return unknown("untracked-index",access->location);
        const char* lower_proof=input.is_signed?nullptr:"unsigned-type";
        if(upper->op==(inside?TokenKind::OP_LAND:TokenKind::OP_LOR)) {
            const auto* lower=builtin_test(upper->left);
            upper=builtin_test(upper->right);
            uint64_t zero=0;
            if(!upper||!lower||lower->op!=(inside?TokenKind::OP_GE:TokenKind::OP_LT)||
               !same_index(lower->left,index)||!integer(lower->right,zero)||zero)
                return unknown("untracked-lower-bound",test.location);
            // Comparing a signed index to unsigned zero cannot exclude negatives.
            IntegralKind compared{};
            const auto* conversion=lower->left->facts->conversion;
            if(input.is_signed&&(!conversion||!conversion->target||
               !IntegralKindOf(conversion->target,compared)||!compared.is_signed))
                return unknown("untracked-lower-bound",lower->location);
            if(input.is_signed)lower_proof="signed-comparison";
        }
        const bool inclusive=upper->op==(inside?TokenKind::OP_LE:TokenKind::OP_GT);
        if(!same_index(upper->left,index)||(!inclusive&&upper->op!=(inside?TokenKind::OP_LT:TokenKind::OP_GE)))
            return unknown("untracked-upper-bound",upper->location);
        const auto& loan=loans_[state->second.active-1];
        uint64_t limit=loan.extent;
        if(!size_of_view(upper->right,view,state->second.type)) {
            IntegralKind literal{};
            if(!integer(upper->right,limit)||!IntegralKindOf(upper->right->facts->type,literal)||
               (literal.is_signed&&limit>>63))return unknown("untracked-upper-bound",upper->right->location);
        }
        if(inclusive) {
            if(limit==uint64_t(-1))return unknown("untracked-upper-bound",upper->right->location);
            ++limit;
        }
        if(!lower_proof) {
            // The converted range of every negative input must lie above
            // the admitting interval. A signed comparison alone cannot do so.
            IntegralKind compared{};
            const auto* c=upper->left->facts->conversion;
            if(!c||!c->target||!IntegralKindOf(c->target,compared)||compared.is_signed||
               compared.bits<input.bits||compared.bits>64||
               limit>ConvertIntegral(uint64_t(0)-(uint64_t(1)<<(input.bits-1)),compared))
                return unknown("untracked-lower-bound",test.location);
            lower_proof="unsigned-conversion";
        }
        const unsigned bits=input.bits-(input.is_signed?1:0);
        if(bits<64&&limit>(uint64_t(1)<<bits))limit=uint64_t(1)<<bits;
        if(!limit)return unknown("unreachable-index",access->location);
        const CheckedIndex check{id(index),test.condition.expression->location,sub.index->location,
                                 upper->right->location,limit,lower_proof};
        return read(access,true,&check);
    }

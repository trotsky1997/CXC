// SPDX-License-Identifier: Apache-2.0
// The output reference is never read. Each successful arm assigns a
// validated ordinal exactly once, after all reads and before returning.
    bool parser_result(const Stmt* set,const Stmt* ret,uint32_t& ordinal) {
        const auto* e=search_expr(set);
        const auto* v=parser_.output;
        if(!v||!query_node(query_switch_,e,ExprKind::Assign,PA::Enum,PA::None))return false;
        const auto& b=static_cast<const BinaryExpr&>(*e);
        if(b.op!=PK::OP_ASS||b.alternative||
           !query_node(query_switch_,b.left,ExprKind::Id,PA::Enum,PA::None,false,v)||
           !unqualified_id(b.left,v->name)||!same_type(b.left->facts->type,v->type->element)||
           !parser_ordinal(b.right,ordinal)||!parser_bool(inert_return(ret),true))return false;
        return true;
    }
    bool parser_length(const Expr* e,const std::string& key,bool con) {
        if(!e||e->kind!=ExprKind::Binary||!e->facts||!plain_prvalue(e)||e->facts->flags||e->facts->entity||
           !query_type(query_switch_,e->facts->type,PA::Size)||!step(e->location))return false;
        const auto* c=e->facts->conversion;
        const auto& diff=static_cast<const BinaryExpr&>(*e);
        if(!pair_standard(c)||!c->initialization||c->constructor||c->argument||c->rvalue_reference||
           c->first!=LvalueTransform::None||c->second!=ValueConversion::None||
           !same_type(c->result,e->facts->type)||!checked_type(c->target)||c->target->cv!=(con?kConst:0)||
           !same_type(c->target->unqualified,c->result)||diff.op!=PK::OP_MINUS||diff.alternative||
           !query_number(query_switch_,diff.right,1,PA::Size)||
           !query_node(query_switch_,diff.left,ExprKind::Sizeof,PA::Size,PA::Size))return false;
        const auto& len=static_cast<const SizeofExpr&>(*diff.left);
        const auto* x=len.operand;
        if(len.type||!query_node(query_switch_,x,ExprKind::Literal,PA::String,PA::None)||
           x->facts->type->bound!=key.size()+1||len.facts->value!=key.size()+1)return false;
        const auto& literal=static_cast<const LiteralExpr&>(*x);
        if(literal.floating||literal.bit_int||literal.imaginary||literal.spelling.length>4096)return false;
        std::vector<uint64_t> scratch;
        StringLiteralFacts info{};
        const auto units=ReadStringCodeUnits(literal,scratch,&info);
        if(!units||info.suffix_length||info.element!=FundamentalType::Char||info.units!=units.size()||
           units.size()!=key.size()+1||units[key.size()])return false;
        for(unsigned i=0;i<key.size();++i)
            if(!step(x->location)||units[i]!=static_cast<unsigned char>(key[i]))return false;
        return true;
    }
    bool parser_prefix(const ParserFrame& f,const Stmt* s) {
        if(!s||s->kind!=StmtKind::If)return false;
        const auto* first=static_cast<const IfStmt*>(s);
        if(first->is_constexpr||first->constexpr_value||first->consteval_kind!=IfStmt::Consteval::None||
           first->condition.declaration)return false;
        const auto* second=search_if(first->else_branch);
        if(!second)return false;
        for(const auto* arm:{first,second}) {
            if(!parser_test(f,arm->condition.expression,PP::Prefix,PO::Zero,false,arm==second))return false;
            auto& row=parser_.tests.back();
            const auto* x=search_expr(arm->then_branch);
            if(!query_node(query_switch_,x,ExprKind::Assign,PA::Size,PA::None))return false;
            const auto& set=static_cast<const BinaryExpr&>(*x);
            if(set.op!=PK::OP_ASS||set.alternative||!query_name(query_switch_,set.left,f.prefix,PA::Size,PA::None)||
               !parser_length(set.right,row.key,false))return false;
            row.prefix_length=static_cast<uint32_t>(row.key.size());
        }
        return true;
    }
    // Walk left-associated short-circuit groups without unbounded recursion.
    // Every comparison has the same success arm and no side effect.
    bool parser_group(const ParserFrame& f,const Stmt* s,bool deployment) {
        const auto* branch=search_if(s);
        const auto* body=branch?search_block(branch->then_branch,deployment?3:2):nullptr;
        if(!body)return false;
        const auto& items=body->items;
        uint32_t ordinal=UINT32_MAX;
        if(!parser_result(items[deployment],items[1+deployment],ordinal))return false;
        const auto* cond=branch->condition.expression;
        if(deployment) {
            const auto* ready=parser_binary(cond,PK::OP_NE);
            const auto* fail=search_if(items[0]);
            if(!ready||!parser_size(ready->left,f.prefix)||!query_number(query_switch_,ready->right,0,PA::Size)||
               !fail||!parser_bool(inert_return(fail->then_branch),false))return false;
            cond=fail->condition.expression;
        }
        std::vector<const Expr*> pending;
        while(cond&&cond->kind==ExprKind::Binary) {
            const auto* pair=parser_binary(cond,deployment?PK::OP_LAND:PK::OP_LOR);
            if(!pair||pending.size()>=255)return false;
            pending.push_back(pair->right);
            cond=pair->left;
        }
        pending.push_back(cond);
        while(!pending.empty()) {
            const auto* e=pending.back();
            pending.pop_back();
            if(deployment)e=parser_not(e);
            if(!e||e->kind!=ExprKind::Call)return false;
            const auto& args=static_cast<const CallExpr*>(e)->arguments;
            if(args.size!=5||!args[4]||args[4]->kind!=ExprKind::KeywordLiteral)return false;
            const bool exact=static_cast<const KeywordLiteralExpr*>(args[4])->keyword==PK::KW_TRUE;
            if((deployment&&!exact)||!parser_test(f,e,deployment?PP::Deployment:PP::Choice,
                    deployment?PO::Prefix:PO::Zero,exact,pending.empty()))return false;
            auto& row=parser_.tests.back();
            if(row.spelling&&(!row.exact||row.ordinal!=ordinal))return false;
            row.result=ordinal;
        }
        return true;
    }

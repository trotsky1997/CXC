// SPDX-License-Identifier: Apache-2.0
// Small, prefix-ordered trees over bound member roles. They consume every
// operand, including unevaluated exception specifications. An unresolved
// operation may have a dependent receiver, never an arbitrary free callee.
    enum class CursorOp {
        First,Second,Current,Count,Local,Self,Zero,One,Max,
        Plus,Minus,Less,Greater,GE,Eq,And,Or,AddTo,TakeFrom,Set,
        Inc,Dec,Post,Neg,Not,Deref,At,Cast,NewSelf,NewUnit,NewProxy,
        Xvalue,Address,Arrow,Read,Compare,Ended,PeerEnded,Insert,
        Append,Test,Eof,Peek,Take,Convert,Buffer
    };
    static bool cursor_role(CursorFrame& a,unsigned role,const Identifier* id) {
        if(!id)return false;
        if(a.protocol[role])return a.protocol[role]==id;
        for(auto* other:a.protocol)if(other==id)return false;
        a.protocol[role]=id;
        return true;
    }
    static bool cursor_operator(const Name* n,TokenKind k) {
        return n&&!n->qualified()&&!n->typename_keyword&&!n->dependent_qualifier&&n->components.size==1&&
            n->last().kind==NameComponentKind::Operator&&n->last().op==k&&!n->last().alternative&&
            !n->last().has_arguments&&!n->last().template_keyword&&!n->last().array_form;
    }
    bool cursor_call(CursorFrame& a,const CallExpr& c,CursorOp x) {
        using X=CursorOp;
        using K=TokenKind;
        const auto* callee=c.callee;
        if(!callee||callee->facts||callee->adl_only||callee->explicit_c_extension)return false;
        const auto* n=expected_id(callee);
        if(x==X::Read||x==X::Ended)return iterator_id(callee,a.read);
        if(x==X::Compare)return iterator_id(callee,a.equality);
        if(x==X::Xvalue)return exchange_move(callee,cursors_.rt,a.from);
        if(x==X::Address) {
            if(!alloc_builtin(&c,GnuBuiltin::AddressOf))return false;
            const auto* id=n->last().identifier;
            if(!element_lookup(a.from,graph_.global,id,callee->location,a.point))return false;
            const auto* g=graph_.names.find(graph_.global,id);
            if(!g)return true;
            const auto* list=g->functions;
            const auto* f=list?function(list->binding):nullptr;
            return f&&!list->next&&f->builtin==BuiltinFunction::Intrinsic;
        }
        if(x==X::Test||x==X::Eof||x==X::Convert)
            return n&&n->components.size==2&&!n->global&&!n->typename_keyword&&invoke_component(n->components[0],0)&&
                invoke_component(n->last(),0)&&n->components[0].identifier==a.policy&&
                cursor_role(a,x==X::Test?2:x==X::Eof?3:4,n->last().identifier);
        if(callee->kind!=ExprKind::Member)return false;
        const auto& m=static_cast<const MemberExpr&>(*callee);
        const bool dot=x==X::Buffer||x==X::PeerEnded||x==X::Arrow;
        if(m.op!=(dot?K::OP_DOT:K::OP_ARROW)||!iterator_id(m.base,dot?(x==X::Arrow?a.local:a.arg):a.field))
            return false;
        if(x==X::Arrow)return cursor_operator(m.member,K::OP_ARROW);
        if(x==X::PeerEnded)return expected_param_name(m.member,a.read);
        if(!plain_name(m.member)||m.member->qualified())return false;
        return cursor_role(a,x==X::Insert||x==X::Append?5:x==X::Buffer?6:x==X::Take?7:8,m.member->last().identifier);
    }
    bool cursor_expression(CursorFrame& a,const Expr* e,const CursorOp*& op,const CursorOp* end) {
        using X=CursorOp;
        using K=TokenKind;
        if(op==end)return false;
        while(e&&e->kind==ExprKind::Paren) {
            if(e->facts||!step(e->location)||e->adl_only||e->explicit_c_extension)return false;
            e=static_cast<const ParenExpr*>(e)->inner;
        }
        if(!e||!step(e->location)||e->facts||e->adl_only||e->explicit_c_extension)return false;
        const auto x=*op++;
        if(x<=X::Local) {
            const auto* id=x==X::First?a.arg:x==X::Second?a.second:x==X::Current?a.field:x==X::Count?a.counter:a.local;
            return id&&iterator_id(e,id);
        }
        if(x==X::Self)return view_keyword(slot_unary(e,K::OP_STAR),K::KW_THIS);
        if(x==X::Zero||x==X::One||x==X::Max)
            return iterator_literal(e,x==X::Zero?"0":x==X::One?"1":"9223372036854775807L");
        if(x<=X::Set) {
            const auto k=x==X::Plus?K::OP_PLUS:x==X::Minus?K::OP_MINUS:x==X::Less?K::OP_LT:x==X::Greater?K::OP_GT:
                x==X::GE?K::OP_GE:x==X::Eq?K::OP_EQ:x==X::And?K::OP_LAND:x==X::Or?K::OP_LOR:
                x==X::AddTo?K::OP_PLUSASS:x==X::TakeFrom?K::OP_MINUSASS:K::OP_ASS;
            const auto* b=iterator_binary(e,k,x>=X::AddTo?ExprKind::Assign:ExprKind::Binary);
            return b&&cursor_expression(a,b->left,op,end)&&cursor_expression(a,b->right,op,end);
        }
        if(x<=X::Deref) {
            if(e->kind!=(x==X::Post?ExprKind::Postfix:ExprKind::Unary))return false;
            const auto& u=static_cast<const UnaryExpr&>(*e);
            return !u.alternative&&u.op==(x==X::Dec?K::OP_DEC:x==X::Neg?K::OP_MINUS:x==X::Not?K::OP_LNOT:
                x==X::Deref?K::OP_STAR:K::OP_INC)&&cursor_expression(a,u.operand,op,end);
        }
        if(x==X::At) {
            if(e->kind!=ExprKind::Subscript)return false;
            const auto& v=static_cast<const SubscriptExpr&>(*e);
            return !v.extended_subscript&&v.multi_arguments.empty()&&cursor_expression(a,v.base,op,end)&&
                cursor_expression(a,v.index,op,end);
        }
        if(x==X::Cast)return cursor_expression(a,iterator_difference_cast(e,a.alias(6)),op,end);
        if(x==X::NewSelf||x==X::NewUnit||x==X::NewProxy) {
            const auto* id=x==X::NewSelf?a.cls->name:x==X::NewUnit?a.first():cursors_.types[Cursors::Proxy]->name;
            if(e->kind==ExprKind::FunctionalCast) {
                const auto& v=static_cast<const FunctionalCastExpr&>(*e);
                return v.type.size==1&&v.type[0].kind==DeclSpecKind::Name&&expected_param_name(v.type[0].name,id)&&
                    !v.compound_type&&!v.braced&&!v.aggregate&&v.arguments.size==1&&cursor_expression(a,v.arguments[0],op,end);
            }
            if(e->kind!=ExprKind::Call)return false;
            const auto& v=static_cast<const CallExpr&>(*e);
            return iterator_id(v.callee,id)&&v.arguments.size==1&&cursor_expression(a,v.arguments[0],op,end);
        }
        if(e->kind!=ExprKind::Call)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const unsigned n=x==X::Test||x==X::Insert?2:x==X::Xvalue||x==X::Address||x==X::Compare||
            x==X::Append||x==X::Convert?1:0;
        if(call.arguments.size!=n||!cursor_call(a,call,x))return false;
        for(const auto* arg:call.arguments)if(!cursor_expression(a,arg,op,end))return false;
        return true;
    }
    bool cursor_tree(CursorFrame& a,const Expr* e,std::initializer_list<CursorOp> tree) {
        auto* op=tree.begin();
        return cursor_expression(a,e,op,tree.end())&&op==tree.end();
    }
    static const Expr* cursor_return(const Stmt* stmt) {
        return stmt&&!stmt->selection_init?inert_return(stmt):nullptr;
    }
    static const Expr* cursor_stmt(const Stmt* stmt) {
        return stmt&&!stmt->selection_init&&stmt->kind==StmtKind::Expression&&
            !static_cast<const ExpressionStmt*>(stmt)->contract_assertion?iterator_statement(stmt):nullptr;
    }
    static const IfStmt* cursor_branch(const Stmt* stmt,bool fixed=false) {
        if(!stmt||stmt->kind!=StmtKind::If||stmt->selection_init)return nullptr;
        const auto& x=static_cast<const IfStmt&>(*stmt);
        return !x.condition.declaration&&x.condition.expression&&x.then_branch&&bool(x.else_branch)==fixed&&
            !x.constexpr_value&&x.is_constexpr==fixed&&x.consteval_kind==IfStmt::Consteval::None?&x:nullptr;
    }

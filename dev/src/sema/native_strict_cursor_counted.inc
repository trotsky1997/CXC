// SPDX-License-Identifier: Apache-2.0
// Count-dependent dispatch. Require the category guards, all pre-update
// traps, reversed distance, and the exception rollback of input postfix.
    bool cursor_switch(CursorFrame& a,const Decl* d,unsigned role) {
        using K=TokenKind;
        if(!d||d->kind!=DeclKind::Simple)return false;
        const auto& spec=static_cast<const SimpleDecl&>(*d);
        if(spec.attributes||spec.decomposition||spec.specifiers.size!=3||
           !cursor_keyword(spec.specifiers[0],K::KW_STATIC)||!cursor_keyword(spec.specifiers[1],K::KW_CONSTEXPR)||
           !cursor_keyword(spec.specifiers[2],K::KW_BOOL)||spec.declarators.size!=1)return false;
        const auto& x=spec.declarators[0];
        const auto* b=x.declared;
        if(!b||!b->entity||b->entity->kind!=EntityKind::Variable||b->declared_in!=a.cls->scope||
           b->kind!=BindingKind::Variable||!iterator_name(x.declarator,false)||
           !expected_param_name(x.declarator->name,b->name)||b->access!=Access::Private||
           !x.initializer||x.initializer->kind!=InitializerKind::Assign||!x.initializer->arguments.empty())return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!v->is_static||!v->is_constexpr||v->member||v->owner!=a.cls->scope||v->name!=b->name||
           !const_bool(v->type)||!same_type(v->type,b->type)||v->is_mutable||graph_.symbol_attributes(v)||
           v->alignment_request||v->is_thread_local)return false;
        a.flag[role]=b->name;
        const auto* e=x.initializer->expression;
        if(role!=2)return cursor_guard(a,e,a.alias(1),role?0:3);
        const auto* pair=iterator_binary(e,K::OP_LOR);
        return pair&&iterator_id(pair->left,a.flag[1])&&cursor_guard(a,pair->right,a.alias(1),1);
    }
    bool cursor_trap(CursorFrame& a,const Stmt* s,std::initializer_list<CursorOp> test) {
        const auto* guard=cursor_branch(s);
        return guard&&cursor_tree(a,guard->condition.expression,test)&&cursor_stmt(guard->then_branch)&&
            iterator_trap(guard->then_branch,a.from,a.point);
    }
    bool cursor_postfix(CursorFrame& a,const Decl* d) {
        using X=CursorOp;
        const auto& body=cursor_body(d);
        const auto* s=body.size==1?cursor_branch(body[0],true):nullptr;
        if(!s||!iterator_id(s->condition.expression,a.flag[0])||
           s->then_branch->kind!=StmtKind::Compound||s->else_branch->kind!=StmtKind::Compound)return false;
        const auto& left=static_cast<const CompoundStmt*>(s->then_branch)->items;
        const auto& right=static_cast<const CompoundStmt*>(s->else_branch)->items;
        if(left.size!=3||right.size!=3||!cursor_tree(a,cursor_stmt(left[0]),{X::Read})||
           !cursor_tree(a,cursor_stmt(left[1]),{X::Dec,X::Count})||
           !cursor_local(a,right[0],false)||!cursor_tree(a,cursor_stmt(right[1]),{X::Inc,X::Self})||
           !cursor_tree(a,cursor_return(right[2]),{X::Local})||!left[2]||left[2]->kind!=StmtKind::Try)return false;
        const auto& t=static_cast<const TryStmt&>(*left[2]);
        if(!t.body||t.body->items.size!=1||!cursor_tree(a,cursor_return(t.body->items[0]),{X::Post,X::Current})||
           t.handlers.size!=1||!t.handlers[0].body||!t.handlers[0].exception.ellipsis)return false;
        const auto& undo=t.handlers[0].body->items;
        return undo.size==2&&cursor_tree(a,cursor_stmt(undo[0]),{X::Inc,X::Count})&&undo[1]&&
            undo[1]->kind==StmtKind::Throw&&!static_cast<const ValueStmt*>(undo[1])->value;
    }
    bool cursor_moves(CursorFrame& a,const Decl* const* m) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        if(!cursor_signature(a,m[27],0,K::OP_INC,T::SelfRef))return false;
        const auto& inc=cursor_body(m[27]);
        if(inc.size!=4||!cursor_tree(a,cursor_stmt(inc[0]),{X::Read})||
           !cursor_tree(a,cursor_stmt(inc[1]),{X::Inc,X::Current})||
           !cursor_tree(a,cursor_stmt(inc[2]),{X::Dec,X::Count})||!cursor_tree(a,cursor_return(inc[3]),{X::Self})||
           !cursor_signature(a,m[28],0,K::OP_INC,T::Auto,T::Int)||!cursor_postfix(a,m[28])||
           !cursor_signature(a,m[29],CursorBoth,K::OP_DEC,T::SelfRef))return false;
        const auto& dec=cursor_body(m[29]);
        if(dec.size!=4||!cursor_trap(a,dec[0],{X::Eq,X::Count,X::Max})||
           !cursor_tree(a,cursor_stmt(dec[1]),{X::Dec,X::Current})||
           !cursor_tree(a,cursor_stmt(dec[2]),{X::Inc,X::Count})||!cursor_tree(a,cursor_return(dec[3]),{X::Self})||
           !cursor_signature(a,m[30],CursorBoth,K::OP_DEC,T::Self,T::Int))return false;
        const auto& post=cursor_body(m[30]);
        if(post.size!=3||!cursor_local(a,post[0],false)||!cursor_tree(a,cursor_stmt(post[1]),{X::Dec,X::Self})||
           !cursor_tree(a,cursor_return(post[2]),{X::Local})||
           !cursor_signature(a,m[31],CursorRandom,K::OP_PLUSASS,T::SelfRef,T::Diff))return false;
        const auto& plus=cursor_body(m[31]);
        const auto* change=plus.size==4?cursor_branch(plus[1]):nullptr;
        if(!change||!iterator_id(change->condition.expression,a.arg)||
           !cursor_trap(a,plus[0],{X::Or,X::Greater,X::First,X::Count,X::And,X::Less,X::First,X::Zero,
                                  X::Greater,X::Count,X::Plus,X::Max,X::First})||
           !cursor_tree(a,cursor_stmt(change->then_branch),{X::AddTo,X::Current,X::First})||
           !cursor_tree(a,cursor_stmt(plus[2]),{X::TakeFrom,X::Count,X::First})||
           !cursor_tree(a,cursor_return(plus[3]),{X::Self})||
           !cursor_signature(a,m[32],CursorRandom,K::OP_MINUSASS,T::SelfRef,T::Diff))return false;
        const auto& sub=cursor_body(m[32]);
        if(sub.size!=2||!cursor_trap(a,sub[0],{X::Eq,X::First,X::Minus,X::Neg,X::Max,X::One})||
           !cursor_tree(a,cursor_return(sub[1]),{X::AddTo,X::Self,X::Neg,X::First}))return false;
        for(unsigned i=0;i<2;++i) {
            if(!cursor_signature(a,m[33+i],CursorRandom|CursorConst,i?K::OP_MINUS:K::OP_PLUS,T::Self,T::Diff))return false;
            const auto& b=cursor_body(m[33+i]);
            if(b.size!=2||!cursor_local(a,b[0],false)||
               !cursor_tree(a,cursor_return(b[1]),{i?X::TakeFrom:X::AddTo,X::Local,X::First}))return false;
        }
        if(!cursor_signature(a,m[35],CursorRandom|CursorFriend,K::OP_PLUS,T::Self,T::Diff,T::Self)||
           !cursor_short(a,m[35],{X::AddTo,X::Second,X::First})||
           !cursor_signature(a,m[36],CursorRandom|CursorConst,K::OP_LSQUARE,T::Result,T::Diff))return false;
        const auto& idx=cursor_body(m[36]);
        return idx.size==2&&cursor_trap(a,idx[0],{X::GE,X::First,X::Count})&&
            cursor_tree(a,cursor_return(idx[1]),{X::At,X::Current,X::First});
    }
    bool cursor_sentinels(CursorFrame& a,const Decl* const* m) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        if(!cursor_comparisons(a,m+37,true)||!cursor_signature(a,m[43],CursorConst,K::OP_MINUS,T::Diff,T::Other))return false;
        const auto& distance=cursor_body(m[43]);
        const auto* diff=distance.size==1?iterator_binary(cursor_return(distance[0]),K::OP_MINUS):nullptr;
        if(!diff||!iterator_id(diff->right,a.counter)||!record_member_read(diff->left,a.arg,a.counter))return false;
        for(unsigned i=0;i<6;++i) {
            const auto* d=m[44+i];
            const auto op=i%3==2?K::OP_MINUS:i%3?K::OP_NE:K::OP_EQ;
            if(!cursor_signature(a,d,CursorSafe|(i<3?CursorConst:CursorFriend),op,
               i%3==2?T::Diff:T::Boolean,T::Sentinel,i<3?T::None:T::Other))return false;
            const auto& r=cursor_body(d);
            if(r.size!=1)return false;
            const auto* e=cursor_return(r[0]);
            if(i%3<2) {
                const auto* test=iterator_binary(e,op);
                if(!test||!iterator_literal(test->right,"0"))return false;
                e=test->left;
            }else if(i==2)e=slot_unary(e,K::OP_MINUS);
            if(i<3?!iterator_id(e,a.counter):!record_member_read(e,a.second,a.counter))return false;
        }
        return true;
    }
    bool cursor_counted(CursorFrame& a,const Decl* const* m) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        if(!cursors_.sentinel||!cursor_access(m[1],K::KW_PUBLIC)||!cursor_traits_aliases(a,*a.cls->templ->definition,2)||
           !cursor_access(m[9],K::KW_PRIVATE))return false;
        for(unsigned i=0;i<3;++i)if(!cursor_switch(a,m[10+i],i))return false;
        const auto* supported=iterator_binary(alloc_condition(m[13]),K::OP_LOR);
        const auto* known=supported?iterator_binary(supported->left,K::OP_LOR):nullptr;
        if(!known||!iterator_id(known->left,a.flag[0])||!iterator_id(known->right,a.flag[2])||
           !cursor_guard(a,supported->right,a.alias(1),2)||!cursor_guard(a,alloc_condition(m[14]),a.alias(4),4)||
           !cursor_field(a,m[15],0,Access::Private)||!cursor_field(a,m[16],1,Access::Private)||
           !cursor_signature(a,m[17],CursorPrivate|CursorConst,K::KW_VOID,T::Void))return false;
        a.read=a.prev;
        const auto& read=cursor_body(m[17]);
        if(read.size!=1||!cursor_trap(a,read[0],{X::Not,X::Count})||!cursor_access(m[18],K::KW_PUBLIC)||
           !cursor_signature(a,m[19],CursorDefault,K::KW_VOID,T::None)||
           !cursor_signature(a,m[20],0,K::KW_VOID,T::None,T::Unit,T::Diff))return false;
        const auto& body=static_cast<const SpecialMemberDecl*>(m[20])->body;
        if(body.body->items.size!=1||!cursor_trap(a,body.body->items[0],{X::Less,X::Second,X::Zero})||
           !cursor_init(a,m[20],{X::Xvalue,X::First},true)||!cursor_base(a,m+21)||
           !cursor_signature(a,m[23],CursorConst|CursorSafe,K::KW_VOID,T::Diff)||
           !cursor_short(a,m[23],{X::Count}))return false;
        for(unsigned i=0;i<2;++i) {
            if(!cursor_signature(a,m[24+i],i?CursorConst:0,K::OP_STAR,T::Result))return false;
            const auto& body=cursor_body(m[24+i]);
            if(body.size!=2||!cursor_tree(a,cursor_stmt(body[0]),{X::Read})||
               !cursor_tree(a,cursor_return(body[1]),{X::Deref,X::Current}))return false;
        }
        return cursor_signature(a,m[26],CursorPointer|CursorSafe|CursorConst,K::OP_ARROW,T::Pointer)&&
            cursor_short(a,m[26],{X::Current})&&cursor_moves(a,m)&&cursor_sentinels(a,m);
    }

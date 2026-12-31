// SPDX-License-Identifier: Apache-2.0
    bool cursor_field(CursorFrame& a,const Decl* d,unsigned index,Access access) {
        using F=Cursors;
        using K=TokenKind;
        const auto* first=a.cls->members;
        const auto* m=index&&first?first->next:first;
        if(!m||m->ordinal!=index||m->access!=access||m->bit_field||m->packed||m->overlapping||
           !m->variable||m->variable->kind!=EntityKind::Variable||!d||d->kind!=DeclKind::Simple||
           (!m->next&&m!=a.cls->last_member))return false;
        const auto& field=static_cast<const SimpleDecl&>(*d);
        if(field.attributes||field.decomposition||field.declarators.size!=1||field.specifiers.size!=1)return false;
        const auto& x=field.declarators[0];
        const auto* b=x.declared;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        const auto* e=v->name?graph_.names.find(a.cls->scope,v->name):nullptr;
        const auto* q=x.declarator;
        if(!e||e->value!=b||!b||b->kind!=BindingKind::Variable||b->entity!=v||b->name!=v->name||
           b->access!=access||!binding_identity(b)||v->owner!=a.cls->scope||!v->member||v->is_static||
           v->is_mutable||v->alignment_request||v->data_member!=m||!q||!q->suffixes.empty()||q->abstract||
           !expected_param_name(q->name,v->name)||!same_type(v->type,b->type)||!checked_type(v->type))return false;
        const auto* init=x.initializer;
        if(init!=v->member_initializer)return false;
        if(a.kind<=F::Reverse) {
            if(!init||init->kind!=InitializerKind::Braced||!init->expression||
               init->expression->kind!=ExprKind::BracedInit||!init->arguments.empty())return false;
            const auto* list=static_cast<const BracedInitList*>(init->expression);
            if(!list->elements.empty()||list->trailing_comma||list->designators||list->has_c_designators)return false;
        }else if(a.kind==F::Input) {
            if(!init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||
               !view_keyword(init->expression,K::KW_NULLPTR))return false;
        }else if(init)return false;
        if(index)a.counter=v->name;else a.field=v->name;
        const auto& spec=field.specifiers[0];
        if(a.kind==F::Input)return cursor_ptr(q,K::OP_STAR)&&v->type->kind==TypeKind::Pointer&&!v->type->cv&&
            spec.kind==DeclSpecKind::Name&&cursor_stream_type(a,spec.name,v->type->element,0,true);
        if(index&&a.kind==F::Insert)return cursor_type(a,CursorType::Position,v->type,&spec,1,q);
        const bool pointer=a.kind>=F::Back&&a.kind<=F::Insert;
        if(!cursor_ptr(q,pointer?K::OP_STAR:K::KW_VOID))return false;
        if(pointer)return cursor_named(spec,a.first())&&v->type->kind==TypeKind::Pointer&&!v->type->cv&&
            same_type(v->type->element,a.unit());
        return cursor_named(spec,index?a.alias(4):a.first())&&same_type(v->type,index?a.types[4]->type:a.unit());
    }
    bool cursor_init(CursorFrame& a,const Decl* d,std::initializer_list<CursorOp> source,bool second=false) {
        using X=CursorOp;
        const auto& body=static_cast<const SpecialMemberDecl*>(d)->body;
        const auto* init=body.ctor_initializer;
        if(body.body->items.size!=unsigned(a.kind==Cursors::Counted)||!init||init->initializers.size!=1+unsigned(second))return false;
        for(unsigned i=0;i<init->initializers.size;++i) {
            const auto& part=init->initializers[i];
            if(part.braced||part.pack||part.list||part.arguments.size!=1||!expected_param_name(part.name,i?a.counter:a.field)||
               (i?!cursor_tree(a,part.arguments[0],{X::Second}):!cursor_tree(a,part.arguments[0],source)))return false;
        }
        return true;
    }
    static const CompoundItems& cursor_body(const Decl* d) {
        return static_cast<const FunctionDecl*>(d)->body.body->items;
    }
    bool cursor_short(CursorFrame& a,const Decl* d,std::initializer_list<CursorOp> result) {
        const auto& items=cursor_body(d);
        return items.size==1&&cursor_tree(a,cursor_return(items[0]),result);
    }
    bool cursor_local(CursorFrame& a,const Stmt* stmt,bool unit) {
        const auto* d=static_cast<const SimpleDecl*>(iterator_declaration(stmt,DeclKind::Simple));
        if(!d||d->attributes||d->decomposition||d->specifiers.size!=1||d->declarators.size!=1)return false;
        if(unit?!cursor_named(d->specifiers[0],a.first()):a.kind==Cursors::Reverse?
           !cursor_named(d->specifiers[0],a.cls->name):!cursor_keyword(d->specifiers[0],TokenKind::KW_AUTO))return false;
        const auto& item=d->declarators[0];
        if(!iterator_name(item.declarator,false)||!item.initializer||item.initializer->kind!=InitializerKind::Assign||
           !item.initializer->arguments.empty()||!cursor_tree(a,item.initializer->expression,{unit?CursorOp::Current:CursorOp::Self}))
            return false;
        a.local=item.declarator->name->last().identifier;
        return a.local&&a.local!=a.arg&&a.local!=a.second&&a.local!=a.first()&&
            a.local!=a.cls->name&&!graph_.names.find(a.cls->scope,a.local);
    }
    bool cursor_step_pair(CursorFrame& a,const Decl* d,bool positive,bool post) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        const bool reverse=a.kind==Cursors::Reverse;
        if(!cursor_signature(a,d,0,positive?K::OP_INC:K::OP_DEC,post?T::Self:T::SelfRef,post?T::Int:T::None))return false;
        const auto& m=cursor_body(d);
        if(m.size!=2+unsigned(post)||(post&&!cursor_local(a,m[0],false)))return false;
        return cursor_tree(a,cursor_stmt(m[post]),{positive!=reverse?X::Inc:X::Dec,post&&!reverse?X::Self:X::Current})&&
            cursor_tree(a,cursor_return(m[post+1]),{post?X::Local:X::Self});
    }
    bool cursor_base(CursorFrame& a,const Decl* const* m) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        const bool move=a.kind==Cursors::Moving;
        if(!cursor_signature(a,m[0],CursorConst|CursorL|CursorSafe,K::KW_VOID,move?T::BaseRef:T::UnitRef)||
           !cursor_short(a,m[0],{X::Current}))return false;
        const auto* id=a.prev;
        return cursor_signature(a,m[1],CursorR|CursorMoveCurrent,K::KW_VOID,move?T::Base:T::Unit)&&
            a.prev==id&&cursor_short(a,m[1],{X::Xvalue,X::Current});
    }
    bool cursor_algebra(CursorFrame& a,const Decl* const* m) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        for(unsigned i=0;i<4;++i)if(!cursor_step_pair(a,m[i],i<2,i%2))return false;
        const bool reverse=a.kind==Cursors::Reverse;
        for(unsigned i=0;i<2;++i) {
            if(!cursor_signature(a,m[4+i],0,i?K::OP_MINUSASS:K::OP_PLUSASS,T::SelfRef,T::Diff))return false;
            const auto& op=cursor_body(m[4+i]);
            if(op.size!=2||!cursor_tree(a,cursor_return(op[1]),{X::Self}))return false;
            const auto* action=op[0];
            if(!reverse) {
                const auto* branch=cursor_branch(action);
                if(!branch||!iterator_id(branch->condition.expression,a.arg))return false;
                action=branch->then_branch;
            }
            if(!cursor_tree(a,cursor_stmt(action),{bool(i)!=reverse?X::TakeFrom:X::AddTo,X::Current,X::First})||
               !cursor_signature(a,m[6+i],CursorConst,i?K::OP_MINUS:K::OP_PLUS,T::Self,T::Diff))return false;
            const auto& result=cursor_body(m[6+i]);
            if(reverse) {
                if(!cursor_short(a,m[6+i],{X::NewSelf,i?X::Plus:X::Minus,X::Current,X::First}))return false;
            }else if(result.size!=2||!cursor_local(a,result[0],false)||
                     !cursor_tree(a,cursor_return(result[1]),{i?X::TakeFrom:X::AddTo,X::Local,X::First}))return false;
        }
        return true;
    }
    bool cursor_comparisons(CursorFrame& a,const Decl* const* m,bool counted) {
        using T=CursorType;using K=TokenKind;
        const K cmp[]={K::OP_EQ,K::OP_NE,K::OP_LT,K::OP_GT,K::OP_LE,K::OP_GE};
        for(unsigned i=0;i<6;++i) {
            if(!cursor_signature(a,m[i],CursorConst,cmp[i],T::Boolean,T::Other))return false;
            const auto& body=cursor_body(m[i]);
            const auto* test=body.size==1?iterator_binary(cursor_return(body[0]),cmp[counted&&i>=2?i^1:i]):nullptr;
            const auto* name=counted?a.counter:a.field;
            if(!test||!iterator_id(test->left,name)||!record_member_read(test->right,a.arg,name))return false;
        }
        return true;
    }
    bool cursor_moving(CursorFrame& a,const Decl* const* m) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        const auto* src=cursor_alias(a,m[1],8,Access::Private);
        if(!src||src->type->specifiers.size!=1||src->type->specifiers[0].kind!=DeclSpecKind::Decltype||
           !selector_empty_declarator(src->type->declarator)||src->declared->type->kind!=TypeKind::TemplateParameter)return false;
        const auto* e=src->type->specifiers[0].operand;
        const auto* call=slot_unary(e,K::OP_STAR);
        const Scope* context=nullptr;
        if(endpoint_decltype(src->declared->type,src->type,context)!=e||context!=a.cls->scope||
           !call||call->kind!=ExprKind::Call||!expected_written_declval(call,cursors_.rt,a.first(),true)||
           !element_namespace(a.from,expected_id(static_cast<const CallExpr*>(call)->callee),cursors_.rt,2,1,a.point))return false;
        const auto* guard=iterator_binary(alloc_condition(m[2]),K::OP_LAND);
        const auto* left=guard?iterator_binary(guard->left,K::OP_LAND):nullptr;
        if(!left||!cursor_guard(a,left->left,a.alias(8),-1)||!cursor_guard(a,left->right,a.alias(8),5)||
           !cursor_guard(a,guard->right,nullptr,6)||!cursor_field(a,m[3],0,Access::Private)||
           !cursor_access(m[4],K::KW_PUBLIC)||!cursor_traits_aliases(a,*a.cls->templ->definition,5))return false;
        if(!cursor_signature(a,m[12],CursorDefault,K::KW_VOID,T::None)||
           !cursor_signature(a,m[13],CursorExplicit|CursorMoveSource,K::KW_VOID,T::None,T::Unit)||
           !cursor_init(a,m[13],{X::Xvalue,X::First})||!cursor_base(a,m+14)||
           !cursor_signature(a,m[16],CursorConst|CursorStar,K::OP_STAR,T::Result)||!cursor_short(a,m[16],{X::Cast,X::Deref,X::Current})||
           !cursor_signature(a,m[17],CursorConst|CursorCopy,K::OP_ARROW,T::Pointer)||!cursor_short(a,m[17],{X::Current})||
           !cursor_signature(a,m[18],CursorConst|CursorIndex,K::OP_LSQUARE,T::Result,T::Diff)||
           !cursor_short(a,m[18],{X::Cast,X::At,X::Current,X::First})||!cursor_algebra(a,m+19)||
           !cursor_signature(a,m[27],CursorFriend,K::OP_PLUS,T::Self,T::Diff,T::Self)||
           !cursor_short(a,m[27],{X::AddTo,X::Second,X::First})||
           !cursor_signature(a,m[28],CursorConst,K::OP_MINUS,T::Diff,T::Other))return false;
        const auto& body=cursor_body(m[28]);
        const auto* value=body.size==1?cursor_return(body[0]):nullptr;
        if(!value||value->facts||value->kind!=ExprKind::Conditional)return false;
        const auto& test=static_cast<const ConditionalExpr&>(*value);
        const auto* eq=iterator_binary(test.condition,K::OP_EQ);
        const auto* diff=iterator_binary(test.else_expr,K::OP_MINUS);
        return eq&&diff&&iterator_literal(test.then_expr,"0")&&iterator_id(eq->left,a.field)&&
            record_member_read(eq->right,a.arg,a.field)&&iterator_id(diff->left,a.field)&&
            record_member_read(diff->right,a.arg,a.field)&&cursor_comparisons(a,m+29,false);
    }
    bool cursor_reverse(CursorFrame& a,const Decl* const* m) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        if(!cursor_access(m[1],K::KW_PUBLIC)||!cursor_traits_aliases(a,*a.cls->templ->definition,2))return false;
        const auto* test=iterator_binary(alloc_condition(m[9]),K::OP_LOR);
        if(!test||!cursor_guard(a,test->left,a.alias(1),1)||!cursor_guard(a,test->right,a.alias(1),0)||
           !cursor_guard(a,alloc_condition(m[10]),a.alias(6),-1)||!cursor_guard(a,alloc_condition(m[11]),a.alias(4),4)||
           !cursor_access(m[12],K::KW_PROTECTED)||!cursor_field(a,m[13],0,Access::Protected)||
           !cursor_access(m[14],K::KW_PUBLIC)||!cursor_signature(a,m[15],CursorDefault,K::KW_VOID,T::None)||
           !cursor_signature(a,m[16],CursorExplicit,K::KW_VOID,T::None,T::Unit)||!cursor_init(a,m[16],{X::First})||
           !cursor_signature(a,m[17],CursorConst,K::KW_VOID,T::Unit)||!cursor_short(a,m[17],{X::Current}))return false;
        for(unsigned i=0;i<2;++i) {
            if(!cursor_signature(a,m[18+i],CursorConst,i?K::OP_ARROW:K::OP_STAR,i?T::Pointer:T::Result))return false;
            const auto& b=cursor_body(m[18+i]);
            if(b.size!=3||!cursor_local(a,b[0],true)||!cursor_tree(a,cursor_stmt(b[1]),{X::Dec,X::Local}))return false;
            if(!i) {
                if(!cursor_tree(a,cursor_return(b[2]),{X::Deref,X::Local}))return false;
            }else {
                const auto* branch=cursor_branch(b[2],true);
                if(!branch||!cursor_guard(a,branch->condition.expression,a.first(),-2)||
                   !cursor_tree(a,cursor_return(branch->then_branch),{X::Local})||
                   !cursor_tree(a,cursor_return(branch->else_branch),{X::Arrow}))return false;
            }
        }
        if(!cursor_algebra(a,m+20)||!cursor_signature(a,m[28],CursorConst,K::OP_MINUS,T::Diff,T::Other))return false;
        const auto& body=cursor_body(m[28]);
        const auto* diff=body.size==1?iterator_binary(cursor_return(body[0]),K::OP_MINUS):nullptr;
        if(!diff||!record_member_read(diff->left,a.arg,a.field)||!iterator_id(diff->right,a.field)||
           !cursor_signature(a,m[29],CursorConst,K::OP_LSQUARE,T::Result,T::Diff)||
           !cursor_short(a,m[29],{X::Deref,X::Plus,X::Self,X::First})||
           !cursor_signature(a,m[30],CursorFriend,K::OP_EQ,T::Boolean,T::Other,T::Other))return false;
        const auto& equal=cursor_body(m[30]);
        const auto* eq=equal.size==1?iterator_binary(cursor_return(equal[0]),K::OP_EQ):nullptr;
        return eq&&record_member_read(eq->left,a.arg,a.field)&&record_member_read(eq->right,a.second,a.field)&&
            cursor_signature(a,m[31],CursorFriend,K::OP_NE,T::Boolean,T::Other,T::Other)&&
            cursor_short(a,m[31],{X::Not,X::Eq,X::First,X::Second});
    }
    bool cursor_output(CursorFrame& a,const Decl* const* m) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        const bool back=a.kind==Cursors::Back;
        const bool insert=a.kind==Cursors::Insert;
        unsigned index=0;
        if(back&&!cursor_access(m[index++],K::KW_PROTECTED))return false;
        if(!cursor_field(a,m[index++],0,back?Access::Protected:Access::Private)||
           (insert&&!cursor_field(a,m[index++],1,Access::Private))||!cursor_access(m[index++],K::KW_PUBLIC))return false;
        if(back) {
            const auto* tag=cursor_alias(a,m[index++],1);
            if(!tag||!cursor_category(a,cursor_alias_name(*tag),4)||
               !same_type(tag->declared->type,cursor_import(a,cursor_alias_name(*tag)->last().identifier)->type))return false;
            for(unsigned i=0;i<4;++i) {
                const auto* d=cursor_alias(a,m[index++],3+i);
                if(!d)return false;
                if(i==1) {
                    if(!cursor_width(a,cursor_alias_name(*d))||!wide_signed(d->declared->type)||d->declared->type->cv)return false;
                }else if(!selector_void_default(d->type)||!IsVoid(d->declared->type)||d->declared->type->cv)return false;
            }
        }
        const auto* alias=cursor_alias(a,m[index++],0);
        if(!alias||!expected_param_name(cursor_alias_name(*alias),a.first())||!same_type(alias->declared->type,a.unit()))return false;
        const unsigned flags=a.kind==Cursors::Front?CursorRegular:0;
        m+=index;
        if(!cursor_signature(a,m[0],flags|(insert?0:CursorExplicit|CursorSafe),K::KW_VOID,T::None,T::Owner,
                             insert?T::Position:T::None)||!cursor_init(a,m[0],{X::Address,X::First},insert))return false;
        for(unsigned i=0;i<2;++i) {
            if(!cursor_signature(a,m[i+1],flags,K::OP_ASS,T::SelfRef,i?T::Transfer:T::Item))return false;
            const auto& rows=cursor_body(m[i+1]);
            if(rows.size!=(insert?3u:2u)||!cursor_tree(a,cursor_return(rows[rows.size-1]),{X::Self}))return false;
            const auto* e=cursor_stmt(rows[0]);
            if(insert) {
                if(!cursor_tree(a,cursor_stmt(rows[1]),{X::Inc,X::Count}))return false;
                if(i?!cursor_tree(a,e,{X::Set,X::Count,X::Insert,X::Count,X::Xvalue,X::First}):
                     !cursor_tree(a,e,{X::Set,X::Count,X::Insert,X::Count,X::First}))return false;
            }else if(i?!cursor_tree(a,e,{X::Append,X::Xvalue,X::First}):!cursor_tree(a,e,{X::Append,X::First}))return false;
        }
        for(const auto* id:cursors_.actions)if(id==a.protocol[5])return false;
        cursors_.actions[unsigned(a.kind)-unsigned(Cursors::Back)]=a.protocol[5];
        for(unsigned i=0;i<3;++i)
            if(!cursor_signature(a,m[3+i],flags|CursorSafe,i?K::OP_INC:K::OP_STAR,i==2&&!insert?T::Self:T::SelfRef,i==2?T::Int:T::None)||
               !cursor_short(a,m[3+i],{X::Self}))return false;
        return true;
    }

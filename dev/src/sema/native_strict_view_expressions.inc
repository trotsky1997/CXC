// SPDX-License-Identifier: Apache-2.0
// The class definition is deferred. Account for every expression while
// checking shape and lexical/type identities only. Never resolve a call,
// substitute a body or claim a runtime pointer/extent proof.
    static bool view_amount(VA t) {return t==VA::Size||t==VA::Number;}
    static bool view_test(VA t) {return t==VA::Bool||t==VA::Pointer||t==VA::Size;}
    static bool view_compatible(VA formal,VA actual) {
        return formal==actual||(formal==VA::Unit&&actual==VA::Ref)||(formal==VA::Output&&actual==VA::View)||
            (formal==VA::Size&&actual==VA::Number);
    }
    static const Identifier* view_id(const Expr* e) {
        const auto* n=expected_id(e);
        return plain_name(n)&&!n->qualified()&&iterator_id(e,n->last().identifier)?n->last().identifier:nullptr;
    }
    VA view_read(const ViewFrame& frame,const Identifier* id,bool member) {
        if(!id)return VA::Bad;
        if(!member) {
            const auto* local=frame.local(id);
            if(local)return local->kind;
            if(id==views_.limit||id==views_.no_match||id==views_.invalid)return VA::Size;
            if(!frame.fn->has_implicit_object())return VA::Bad;
        }
        if(id==views_.pointer->name)return VA::Pointer;
        if(id==views_.count->name)return VA::Size;
        return VA::Bad;
    }
    VA view_policy_call(const ViewFrame& frame,const Name* n,const VA* args,unsigned count) {
        if(!n||n->components.size!=2||n->global||n->typename_keyword||
           !invoke_component(n->components[0],0)||n->components[0].identifier!=views_.policy_name||
           !invoke_component(n->last(),0))return VA::Bad;
        const auto* name=n->last().identifier;
        if(name==units_.methods[3]->name&&count==3&&args[0]==VA::Pointer&&args[1]==VA::Size&&args[2]==VA::Ref) {
            view_edges_[frame.fn].push_back({units_.methods[3],ViewOp::Policy});
            return VA::Pointer;
        }
        if((name==units_.methods[0]->name||name==units_.methods[1]->name)&&count==2&&args[0]==VA::Ref&&
           (args[1]==VA::Ref||args[1]==VA::Unit)) {
            view_edges_[frame.fn].push_back({units_.methods[name==units_.methods[0]->name?0:1],ViewOp::Policy});
            return VA::Bool;
        }
        return VA::Bad;
    }
    VA view_call(ViewFrame& frame,const CallExpr& call,unsigned level) {
        const auto* callee=call.callee;
        const unsigned count=call.arguments.size;
        if(!callee||callee->facts||callee->adl_only||count>5)return VA::Bad;
        VA args[5]{};
        for(unsigned i=0;i<count;++i) {
            args[i]=view_expr(frame,call.arguments[i],level+1);
            if(args[i]==VA::Bad||args[i]==VA::Void)return VA::Bad;
        }
        const bool method=callee->kind==ExprKind::Member;
        const Name* n=nullptr;
        if(method) {
            const auto& access=static_cast<const MemberExpr&>(*callee);
            if(access.op!=TokenKind::OP_DOT||view_expr(frame,access.base,level+1)!=VA::View)return VA::Bad;
            n=access.member;
        }else {
            if(callee->kind!=ExprKind::Id)return VA::Bad;
            n=expected_id(callee);
            if(n&&n->components.size==2)return view_policy_call(frame,n,args,count);
        }
        if(!plain_name(n)||n->qualified()||!n->last().identifier||n->typename_keyword)return VA::Bad;
        const auto* name=n->last().identifier;
        if(!method&&frame.local(name))return VA::Bad;
        const auto* entry=graph_.names.find(views_.pattern->scope,name);
        const FunctionEntity* match=nullptr;
        if(!entry||entry->type||entry->tag)return VA::Bad;
        for(const auto* op=entry->functions;op;op=op->next) {
            const auto* b=op->binding;
            const auto* f=function(b);
            if(!step(call.location)||!f||b->introduced_by_using||f->owner!=views_.pattern->scope||f->name!=name||
               f->is_operator||f->constructor||!f->parameters||!f->type||f->type->kind!=TypeKind::Function||
               f->parameters->parameters.size!=f->type->param_count||f->type->param_count>5)return VA::Bad;
            const auto* sig=f->type;
            if(count>sig->param_count||(!method&&!frame.fn->has_implicit_object()&&!f->is_static))continue;
            bool possible=true;
            for(unsigned i=0;i<count;++i) {
                const auto formal=view_type(sig->params[i]);
                if(!view_compatible(formal,args[i]))possible=false;
            }
            for(unsigned i=count;i<sig->param_count;++i)
                if(!f->parameters->parameters[i]->default_argument)possible=false;
            if(possible) {
                if(match||frame.fn==f)return VA::Bad;
                match=f;
            }
        }
        if(match) {
            for(unsigned i=0;i<count;++i)
                if(args[i]==VA::View&&view_type(match->type->params[i])==VA::View&&
                   frame.local(view_id(call.arguments[i])))
                    view_edges_[frame.fn].push_back({nullptr,ViewOp::Copy});
            view_edges_[frame.fn].push_back({match});
        }
        return match?view_type(match->type->element):VA::Bad;
    }
    VA view_expr(ViewFrame& frame,const Expr* e,unsigned level) {
        using E=ExprKind;
        using K=TokenKind;
        if(!e||level>32||e->facts||e->adl_only||e->explicit_c_extension||!step(e->location))return VA::Bad;
        const auto child=[&](const Expr* operand){return view_expr(frame,operand,level+1);};
        switch(e->kind) {
        case E::Id:return view_read(frame,view_id(e),false);
        case E::Member:{
            const auto& m=static_cast<const MemberExpr&>(*e);
            if(m.op!=K::OP_DOT||!plain_name(m.member)||m.member->qualified()||child(m.base)!=VA::View)return VA::Bad;
            return view_read(frame,m.member->last().identifier,true);
        }
        case E::Call:return view_call(frame,static_cast<const CallExpr&>(*e),level);
        case E::Literal:return iterator_literal(e,"0")||iterator_literal(e,"1")?VA::Number:VA::Bad;
        case E::KeywordLiteral:
            if(view_keyword(e,K::KW_NULLPTR))return VA::Null;
            return view_keyword(e,K::KW_TRUE)||view_keyword(e,K::KW_FALSE)?VA::Bool:VA::Bad;
        case E::Paren:return child(static_cast<const ParenExpr*>(e)->inner);
        case E::Subscript:{
            const auto& x=static_cast<const SubscriptExpr&>(*e);
            const auto base=child(x.base);
            return !x.extended_subscript&&x.multi_arguments.empty()&&(base==VA::Pointer||base==VA::View)&&
                view_amount(child(x.index))?VA::Ref:VA::Bad;
        }
        case E::Unary:{
            const auto& u=static_cast<const UnaryExpr&>(*e);
            if(u.alternative)return VA::Bad;
            if(u.op==K::OP_STAR&&frame.fn->has_implicit_object()&&view_keyword(u.operand,K::KW_THIS))return VA::View;
            if(u.op==K::OP_MINUS&&iterator_literal(u.operand,"1"))return VA::Number;
            if(u.op==K::OP_LNOT&&view_test(child(u.operand)))return VA::Bool;
            if(u.op==K::OP_AMP&&view_id(u.operand)&&child(u.operand)==VA::Unit)return VA::Pointer;
            return VA::Bad;
        }
        case E::Binary:{
            const auto& b=static_cast<const BinaryExpr&>(*e);
            if(b.alternative)return VA::Bad;
            const auto lhs=child(b.left),rhs=child(b.right);
            if(lhs==VA::Bad||rhs==VA::Bad)return VA::Bad;
            if(b.op==K::OP_LAND||b.op==K::OP_LOR)return view_test(lhs)&&view_test(rhs)?VA::Bool:VA::Bad;
            if(b.op==K::OP_NE&&((lhs==VA::Pointer&&rhs==VA::Null)||(lhs==VA::Ref&&rhs==VA::Unit)))return VA::Bool;
            if(b.op==K::OP_PLUS&&lhs==VA::Pointer&&rhs==VA::Size)return VA::Pointer;
            if(!view_amount(lhs)||!view_amount(rhs))return VA::Bad;
            if(b.op==K::OP_PLUS||b.op==K::OP_MINUS)return lhs==VA::Size?VA::Size:VA::Bad;
            if(b.op==K::OP_EQ||b.op==K::OP_NE||b.op==K::OP_LT||b.op==K::OP_GT||b.op==K::OP_LE||b.op==K::OP_GE)
                return VA::Bool;
            return VA::Bad;
        }
        case E::Conditional:{
            const auto& q=static_cast<const ConditionalExpr&>(*e);
            if(child(q.condition)!=VA::Bool)return VA::Bad;
            const auto a=child(q.then_expr),b=child(q.else_expr);
            return a==b?a:VA::Bad;
        }
        case E::FunctionalCast:{
            const auto& x=static_cast<const FunctionalCastExpr&>(*e);
            if(x.compound_type||x.compound_storage||x.compound_static||x.compound_static_copy||x.aggregate||
               x.type.size!=1)return VA::Bad;
            if(x.braced)return x.arguments.empty()&&x.braced->elements.empty()&&!x.braced->facts&&
                view_named(x.type[0],views_.unit->name)?VA::Unit:VA::Bad;
            if(!view_named(x.type[0],views_.pattern->name)||x.arguments.size<1||x.arguments.size>2||
               child(x.arguments[0])!=VA::Pointer)return VA::Bad;
            view_edges_[frame.fn].push_back({view_constructor_pattern(x.arguments.size==2?1:2)});
            return x.arguments.size==1||view_amount(child(x.arguments[1]))?VA::View:VA::Bad;
        }
        default:return VA::Bad;
        }
    }
    bool view_local(ViewFrame& frame,const Decl* d,unsigned depth) {
        if(!d||d->kind!=DeclKind::Simple)return false;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.attributes||s.decomposition||s.declarators.size!=1||s.specifiers.size<1||s.specifiers.size>2)return false;
        const auto& x=s.declarators[0];
        const auto* b=x.declared;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        if(!v||!v->name||!v->owner||v->owner->kind!=ScopeKind::Block||!enclosing_scope(frame.fn->scope,v->owner)||
           v->is_static||v->is_extern||v->is_thread_local||v->is_constexpr||v->member||v->structured_binding||
           v->constructor||v->alignment_request||v->c_scope_cleanup||b->declared_in!=v->owner||
           b->kind!=BindingKind::Variable||b->name!=v->name||!same_type(b->type,v->type)||
           !search_scalar_declarator(x.declarator)||!expected_param_name(x.declarator->name,v->name)||
           graph_.names.find(views_.pattern->scope,v->name)||v->name==views_.primary->name||v->name==views_.unit->name)
            return false;
        const auto* e=graph_.names.find(v->owner,v->name);
        if(!e||e->value!=b)return false;
        const auto* init=x.initializer;
        if(!init)view_edges_[frame.fn].push_back({view_constructor_pattern(0)});
        if(!init)return s.specifiers.size==1&&view_named(s.specifiers[0],views_.pattern->name)&&
            view_type(b->type)==VA::View&&frame.add(v->name,VA::View);
        const bool fixed=s.specifiers.size==2;
        if(init->kind!=InitializerKind::Assign||!init->arguments.empty()||
           !view_amount(view_expr(frame,init->expression,depth+1))||
           (fixed&&!search_word(s.specifiers[0],TokenKind::KW_CONST))||
           b->type->cv!=(fixed?kConst:0)||!view_class_width(s.specifiers[fixed])||
           !same_type(b->type->unqualified,views_.width))return false;
        return frame.add(v->name,VA::Size,!fixed);
    }
    bool view_failure(ViewFrame& frame,const Expr* e) {
        // The hook can only appear in the throwing, const accessors.
        // Trapping preconditions and noexcept members stay distinct.
        const auto* method=frame.fn;
        if(!method->has_implicit_object()||method->nothrow||method->type->function_cv!=kConst||
           (frame.result!=VA::View&&frame.result!=VA::Ref)||
           method->type->param_count!=(frame.result==VA::View?2u:1u))return false;
        for(unsigned i=0;i<method->type->param_count;++i)
            if(!same_type(method->type->params[i],views_.width))return false;
        if(!e||e->kind!=ExprKind::Call||e->facts)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* n=expected_id(call.callee);
        if(!call.arguments.empty()||!plain_name(n)||n->components.size!=4||!call.callee||call.callee->facts||
           call.callee->adl_only||frame.local(n->components[0].identifier))return false;
        const Scope* scope=graph_.global;
        for(unsigned i=0;i<3;++i) {
            const auto* slot=graph_.names.find(scope,n->components[i].identifier);
            const auto* b=slot?slot->type:nullptr;
            if(!b||!b->entity||b->entity->kind!=EntityKind::Namespace)return false;
            scope=static_cast<const NamespaceEntity*>(b->entity)->scope;
            if(!scope)return false;
        }
        if(!element_namespace(frame.fn->scope,n,scope,3,1,frame.fn->definition_ordinal))return false;
        const auto* slot=graph_.names.find(scope,n->last().identifier);
        const auto* fn=slot?function(slot->value):nullptr;
        if(!fn||fn->c_linkage||fn->nothrow||fn->owner!=scope||!unused_terminators_.contains(fn)||
           !query_lookup(scope,fn,false)||(views_.failure&&views_.failure!=fn))return false;
        views_.failure=fn;
        view_edges_[frame.fn].push_back({fn});
        return true;
    }
    bool view_step(const ViewFrame& frame,const Expr* e,TokenKind op) {
        if(!e||e->kind!=ExprKind::Unary||e->facts)return false;
        const auto& u=static_cast<const UnaryExpr&>(*e);
        const auto* v=frame.local(view_id(u.operand));
        return v&&v->index&&u.op==op&&!u.alternative;
    }
    bool view_statement(ViewFrame& frame,const Stmt* s,unsigned depth) {
        using K=TokenKind;
        if(!s||s->selection_init||depth>32||!step(s->location))return false;
        switch(s->kind) {
        case StmtKind::Compound:{
            const auto& block=static_cast<const CompoundStmt&>(*s);
            if(block.items.size>12)return false;
            const unsigned saved=frame.used;
            for(auto* item:block.items)if(!view_statement(frame,item,depth+1))return false;
            frame.used=saved;
            return true;
        }
        case StmtKind::Declaration:
            return view_local(frame,static_cast<const DeclarationStmt&>(*s).declaration,depth);
        case StmtKind::If:{
            const auto* b=search_if(s);
            return b&&view_test(view_expr(frame,b->condition.expression,depth+1))&&
                b->then_branch&&b->then_branch->kind!=StmtKind::Declaration&&view_statement(frame,b->then_branch,depth+1);
        }
        case StmtKind::While:{
            const auto& loop=static_cast<const ConditionalLoopStmt&>(*s);
            return !loop.condition.declaration&&view_expr(frame,loop.condition.expression,depth+1)==VA::Bool&&
                view_step(frame,iterator_statement(loop.body),K::OP_INC);
        }
        case StmtKind::For:{
            const auto& loop=static_cast<const ForStmt&>(*s);
            const unsigned saved=frame.used;
            if(loop.init_expression)return false;
            if(loop.init_declaration) {
                if(!loop.condition||loop.condition->declaration||!view_local(frame,loop.init_declaration,depth+1)||
                   view_expr(frame,loop.condition->expression,depth+1)!=VA::Bool||!view_step(frame,loop.iteration,K::OP_INC))
                    return false;
            }else if(loop.condition||loop.iteration||!loop.body||loop.body->kind!=StmtKind::Compound)return false;
            if(!view_statement(frame,loop.body,depth+1))return false;
            frame.used=saved;
            return true;
        }
        case StmtKind::Return:{
            ++frame.returns;
            const auto* ret=inert_return(s);
            if(ret&&frame.result==VA::View&&frame.local(view_id(ret)))
                view_edges_[frame.fn].push_back({nullptr,ViewOp::Move});
            return ret&&frame.result!=VA::Void&&view_expr(frame,ret,depth+1)==frame.result;
        }
        case StmtKind::Expression:{
            const auto* e=iterator_statement(s);
            if(!e||e->facts)return false;
            if(e->kind==ExprKind::Call) {
                if(!iterator_trap(s,frame.fn->scope,frame.fn->definition_ordinal))return view_failure(frame,e);
                view_edges_[frame.fn].push_back({nullptr,ViewOp::Trap});
                return true;
            }
            if(e->kind==ExprKind::Unary)return view_step(frame,e,K::OP_DEC);
            if(e->kind!=ExprKind::Assign)return false;
            const auto& a=static_cast<const BinaryExpr&>(*e);
            const auto* id=view_id(a.left);
            if(!id||a.alternative)return false;
            const auto rhs=view_expr(frame,a.right,depth+1);
            if(const auto* local=frame.local(id)) {
                if(local->kind==VA::Output)view_edges_[frame.fn].push_back({nullptr,ViewOp::Assign});
                return a.op==K::OP_ASS&&((local->kind==VA::Element&&rhs==VA::Ref)||
                    (local->kind==VA::Output&&rhs==VA::View));
            }
            return frame.fn->has_implicit_object()&&!frame.fn->type->function_cv&&
                ((id==views_.pointer->name&&a.op==K::OP_ASS&&rhs==VA::Pointer)||
                 (id==views_.count->name&&a.op==K::OP_MINUSASS&&rhs==VA::Size));
        }
        default:return false;
        }
    }

// SPDX-License-Identifier: Apache-2.0
// The metadata is a five-tuple. Clearing, installing, copying, moving and
// destroying must use the same fields. In particular a moved-from owner
// becomes empty before the indirect transfer and reset clears before
// destruction. No indirect call is proved executable by these predicates.
    static const Expr* callback_store(const Stmt* s,const Identifier* name) {
        const auto* set=wide_set(s);
        return set&&iterator_id(set->left,name)?set->right:nullptr;
    }
    static const Expr* callback_void_cast(const Expr* e) {
        if(!e||e->facts||e->kind!=ExprKind::Cast)return nullptr;
        const auto& x=static_cast<const CastExpr&>(*e);
        return x.cast==TokenKind::KW_STATIC_CAST&&x.type&&x.type->specifiers.size==1&&
            search_word(x.type->specifiers[0],TokenKind::KW_VOID)&&
            cast_reference_declarator(x.type->declarator,TokenKind::OP_STAR,true,false)?x.operand:nullptr;
    }
    static const Expr* callback_source(const Expr* e,const Identifier* type,bool cv) {
        if(!e||e->facts||e->kind!=ExprKind::Cast)return nullptr;
        const auto& x=static_cast<const CastExpr&>(*e);
        const auto* t=x.type;
        return x.cast==TokenKind::KW_STATIC_CAST&&t&&t->specifiers.size==1u+cv&&
            (!cv||search_word(t->specifiers[0],TokenKind::KW_CONST))&&view_named(t->specifiers[cv],type)&&
            cast_reference_declarator(t->declarator,TokenKind::OP_STAR,true,false)?x.operand:nullptr;
    }
    // An initializer may mention a local only by its own unqualified
    // binding. Do not accept shadowing any data member or dependent alias.
    const Identifier* callback_local(const CallbackMethod& m,const Stmt* s,const Expr*& e,
                                     int field=-1,bool cv=false,bool value=false) {
        using K=TokenKind;
        const auto* d=static_cast<const SimpleDecl*>(iterator_declaration(s,DeclKind::Simple));
        if(!d||s->selection_init||d->attributes||d->decomposition||d->declarators.size!=1||
           d->specifiers.size!=1u+cv||(cv&&!search_word(d->specifiers[0],K::KW_CONST)))return nullptr;
        const auto& x=d->declarators[0];
        const auto* v=writer_variable(&x,false);
        if(!v||!v->defined||!x.declarator||!expected_param_name(x.declarator->name,v->name)||v->uninitialized||
           v->init_capture||v->is_inline||v->templ||!enclosing_scope(m.fn->scope,v->owner)||
           v->name==m.type[0]||v->name==m.type[1]||!checked_type(v->type)||
           graph_.names.find(m.fn->scope,v->name)||graph_.symbol_attributes(v)||graph_.asm_label(v))return nullptr;
        const auto* visible=graph_.names.find(v->owner,v->name);
        if(!visible||visible->value!=x.declared||
           !callback_unshadowed(m.fn->owner,v->name,field==1&&m.fn==callback_.owner[29].fn))return nullptr;
        const auto& spec=d->specifiers[cv];
        if(field>=0) {
            if(!same_type(v->type,callback_.fields[field]->type))return nullptr;
            if(field==1) {
                if(!search_word(spec,K::KW_VOID)||!cast_reference_declarator(x.declarator,K::OP_STAR,false,false))
                    return nullptr;
            }else if(!iterator_name(x.declarator,false)||
                     !view_named(spec,callback_.types[field==2?0:field-1]->name))return nullptr;
        }else if(value) {
            if(!cv||v->type->cv!=kConst||!pair_bool(v->type->unqualified)||!search_word(spec,K::KW_BOOL)||
               !iterator_name(x.declarator,false))return nullptr;
        }else {
            const auto* t=alloc_pointee(v->type,false,cv);
            if(!t||!same_type(t,HeadOf(m.fn)->parameters[0]->type)||!view_named(spec,m.type[0])||
               !cast_reference_declarator(x.declarator,K::OP_STAR,false,false))return nullptr;
        }
        e=x.initializer->expression;
        return v->name;
    }
    static bool callback_name(const NameComponent& x,const Identifier* name,const Identifier* t,bool qualified=false) {
        return x.kind==NameComponentKind::Identifier&&!x.expanded&&x.identifier==name&&x.has_arguments&&
            x.template_keyword==qualified&&x.arguments.size==1&&selector_written_type_arg(x.arguments[0],t);
    }
    static bool callback_address(const Expr* e,const Identifier* member,const Identifier* t) {
        const auto* operand=wide_unary(e,TokenKind::OP_AMP);
        const auto* n=expected_id(operand);
        return n&&!operand->facts&&!n->global&&!n->typename_keyword&&!n->dependent_qualifier&&
            n->components.size==1&&callback_name(n->last(),member,t);
    }
    const Expr* callback_construct(const Expr* e,const Identifier* receiver,const Identifier* t) {
        const auto* call=writer_call(e,1,nullptr);
        if(!call||call->callee->kind!=ExprKind::Member)return nullptr;
        const auto& m=static_cast<const MemberExpr&>(*call->callee);
        const auto* n=m.member;
        return m.op==TokenKind::OP_DOT&&iterator_id(m.base,receiver)&&n&&!n->global&&!n->typename_keyword&&
            !n->dependent_qualifier&&n->components.size==1&&callback_name(n->last(),slot_.make->name,t)?
            call->arguments[0]:nullptr;
    }
    const Expr* callback_destroy(const Stmt* s) {
        const auto* call=writer_call(wide_statement(s),1,nullptr);
        const auto* n=call?expected_id(call->callee):nullptr;
        return plain_name(n)&&!n->global&&!n->typename_keyword&&n->components.size==2&&
            n->components[0].identifier==callback_.types[1]->name&&n->last().identifier==slot_.drop->name?
            call->arguments[0]:nullptr;
    }
    bool callback_forward(const Expr* e,const CallbackMethod& m,const Identifier* type) {
        const auto* call=writer_call(e,1,nullptr);
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!n||!element_namespace(m.fn->scope,n,callback_.rt,2)||!invoke_component(n->last(),1)||
           !selector_written_type_arg(n->last().arguments[0],type)||!iterator_id(call->arguments[0],m.arg[0]))return false;
        const auto* entry=graph_.names.find(callback_.rt,n->last().identifier);
        unsigned count=0;
        for(auto* it=entry?entry->functions:nullptr;it;it=it->next) {
            if(!step(e->location)||!it->binding||it->binding->introduced_by_using)return false;
            auto fn=inert_functions_.find(function(it->binding));
            if(fn==inert_functions_.end()||fn->second.role!=InertRole::Forward)return false;
            ++count;
        }
        return count==2;
    }
    bool callback_transfer(const CallbackMethod& m,bool move) {
        const auto& body=*m.body;
        if(body.size!=(move?4u:2u))return false;
        const Expr *first=nullptr,*init=nullptr;
        const auto* src=callback_local(m,body[0],first,-1,!move);
        if(!src||!iterator_id(callback_source(first,m.type[0],!move),m.arg[0]))return false;
        if(!move) {
            const auto* read=callback_construct(callback_void_cast(inert_return(body[1])),m.arg[1],m.type[0]);
            return iterator_id(wide_unary(read,TokenKind::OP_STAR),src);
        }
        const auto* dst=callback_local(m,body[1],init);
        const auto* read=callback_construct(init,m.arg[1],m.type[0]);
        const auto* arg=opt_forwarded(m.fn,read,true);
        return dst&&dst!=src&&iterator_id(wide_unary(arg,TokenKind::OP_STAR),src)&&
            iterator_id(callback_destroy(body[2]),src)&&iterator_id(callback_void_cast(inert_return(body[3])),dst);
    }
    bool callback_build() {
        const auto& rows=callback_.owner;
        const auto& a=callback_.fields;
        const auto& m=rows[18];
        const auto& body=*m.body;
        if(body.size!=10)return false;
        const auto* test=expected_noexcept(alloc_condition(slot_declaration(body[1])));
        const auto* check=test?wide_construct(test->operand,1):nullptr;
        if(!check||!view_named(check->type[0],m.type[0])||
           !expected_written_declval(check->arguments[0],callback_.rt,m.type[0],true))return false;
        const auto* guard=search_if(body[2]);
        if(!wide_clean_if(guard)||!iterator_id(guard->condition.expression,a[1]->name)||
           !view_keyword(inert_return(guard->then_branch),TokenKind::KW_FALSE))return false;
        const Expr* init=nullptr;
        const auto* local=callback_local(m,body[3],init);
        const auto* input=callback_construct(init,a[0]->name,m.type[0]);
        if(!local||!callback_forward(input,m,m.type[1])||
           !iterator_id(callback_void_cast(callback_store(body[4],a[1]->name)),local)||
           !iterator_id(callback_store(body[5],a[2]->name),m.arg[1]))return false;
        for(unsigned i=0;i<3;++i)
            if(!callback_address(callback_store(body[6+i],a[3+i]->name),rows[11+i].fn->name,m.type[0]))return false;
        return view_keyword(inert_return(body[9]),TokenKind::KW_TRUE);
    }
    bool callback_reset(bool move) {
        const auto& rows=callback_.owner;
        const auto& m=rows[move?26:29];
        const auto& a=callback_.fields;
        const auto* guard=m.body->size==1?search_if((*m.body)[0]):nullptr;
        const auto* block=wide_clean_if(guard)?iterator_block(guard->then_branch,move?11:4):nullptr;
        if(!block||!opt_receiver(guard->condition.expression,a[1]->name,m.arg[0]))return false;
        const auto& body=*block;
        const Identifier* saved[6]{};
        const unsigned slots=move?5:2;
        for(unsigned i=0;i<slots;++i) {
            const unsigned j=move?i+1:i?5:1;
            const Expr* e=nullptr;
            saved[j]=callback_local(m,body[i],e,j);
            if(!saved[j]||!opt_receiver(e,a[j]->name,m.arg[0]))return false;
            for(unsigned k=1;k<j;++k)if(saved[j]==saved[k])return false;
        }
        if(!sh_call(wide_statement(body[slots]),rows[14].fn->name,0,m.arg[0]))return false;
        if(!move) {
            const auto* call=sh_call(wide_statement(body[3]),saved[5],1);
            return call&&iterator_id(call->arguments[0],saved[1]);
        }
        const auto* call=sh_call(callback_store(body[6],a[1]->name),saved[4],2);
        if(!call||!iterator_id(call->arguments[0],saved[1])||!iterator_id(call->arguments[1],a[0]->name))return false;
        for(unsigned i=2;i<6;++i)if(!iterator_id(callback_store(body[i+5],a[i]->name),saved[i]))return false;
        return true;
    }
    bool callback_copy() {
        using K=TokenKind;
        const auto& a=callback_.fields;
        const auto& m=callback_.owner[28];
        const auto& body=*m.body;
        if(body.size!=7)return false;
        const auto* s=search_if(body[0]);
        const auto* last=wide_clean_if(s)?iterator_binary(s->condition.expression,K::OP_LOR):nullptr;
        const auto* first=last?iterator_binary(last->left,K::OP_LOR):nullptr;
        const auto* self=first?iterator_binary(first->left,K::OP_EQ):nullptr;
        const auto* source=m.arg[0];
        if(!self||!view_keyword(self->left,K::KW_THIS)||!iterator_id(wide_unary(self->right,K::OP_AMP),source)||
           !iterator_id(first->right,a[1]->name)||!iterator_id(wide_member(wide_unary(last->right,K::OP_LNOT),a[1]->name),source)||
           !view_keyword(inert_return(s->then_branch),K::KW_FALSE))return false;
        const auto* call=sh_call(callback_store(body[1],a[1]->name),a[3]->name,2,source);
        if(!call||!iterator_id(wide_member(call->arguments[0],a[1]->name),source)||
           !iterator_id(call->arguments[1],a[0]->name))return false;
        for(unsigned i=2;i<6;++i)if(!iterator_id(wide_member(callback_store(body[i],a[i]->name),a[i]->name),source))return false;
        return view_keyword(inert_return(body[6]),K::KW_TRUE);
    }
    bool callback_lifetime() {
        const auto& x=callback_.owner;
        const auto& a=callback_.fields;
        if(!callback_transfer(x[11],false)||!callback_transfer(x[12],true)||x[13].body->size!=1||
           !iterator_id(callback_source(callback_destroy((*x[13].body)[0]),x[13].type[0],false),x[13].arg[0])||
           x[14].body->size!=5||x[16].body->size!=1||x[17].body->size!=1||!callback_build())return false;
        for(unsigned i=1;i<6;++i) {
            if(!slot_nullptr(callback_store((*x[14].body)[i-1],a[i]->name))||
               !slot_nullptr(sh_init(x[20].fn,i-1,5,a[i]->name)))return false;
        }
        for(unsigned i=1;i<=2;++i)if(!iterator_id(inert_return((*x[15+i].body)[0]),a[i]->name))return false;
        for(unsigned i:{21u,25u,26u}) {
            const auto& list=x[i].fn->body->ctor_initializer->initializers;
            if(list.size!=1||list[0].pack||list[0].braced||list[0].list||!list[0].arguments.empty()||
               !expected_param_name(list[0].name,callback_.storage->name))return false;
        }
        if(x[20].body->size||x[21].body->size||x[24].body->size!=1||x[25].body->size!=1||x[27].body->size!=1||
           !sh_call(wide_statement((*x[24].body)[0]),x[29].fn->name))return false;
        const auto* copy=sh_call(wide_statement((*x[25].body)[0]),x[28].fn->name,1);
        const auto* truth=iterator_binary(inert_return((*x[27].body)[0]),TokenKind::OP_NE);
        if(!copy||!iterator_id(copy->arguments[0],x[25].arg[0])||!truth||
           !iterator_id(truth->left,a[1]->name)||!slot_nullptr(truth->right)||
           !callback_reset(true)||!callback_reset(false)||!callback_copy())return false;
        return true;
    }

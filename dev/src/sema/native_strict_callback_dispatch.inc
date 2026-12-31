// SPDX-License-Identifier: Apache-2.0
// Validate both unevaluated signatures and the dependent invocation.
// A throwing call must happen before the separate destination write.
    const Expr* callback_probe_integer(const Expr* e,const FunctionEntity* declval) {
        const auto* t=writer_call(e,0,nullptr);
        const auto* n=t?expected_id(t->callee):nullptr;
        if(!n||!invoke_component(n->last(),1)||n->last().identifier!=declval->name||
           !element_namespace(callback_.call[4].fn->scope,n,callback_.rt,2))return nullptr;
        const auto& arg=n->last().arguments[0];
        const auto* id=arg.type;
        return !arg.pack&&!arg.expression&&id&&id->specifiers.size==1&&
            search_word(id->specifiers[0],TokenKind::KW_INT)&&
            cast_reference_declarator(id->declarator,TokenKind::OP_AMP,true,false)?e:nullptr;
    }
    bool callback_probe(const Expr* e) {
        const auto& cb=callback_;
        // The callable result depends on all three lvalue arguments.
        const auto* call=writer_call(e,3,nullptr);
        const auto* dv=call?expected_written_declval(call->callee,cb.rt,cb.call[4].type[0],true):nullptr;
        const auto* p=cb.client->templ->head;
        if(!dv||!callback_probe_integer(call->arguments[0],dv)||
           expected_written_declval(call->arguments[1],cb.rt,p->parameters[0]->name,false)!=dv||
           expected_written_declval(call->arguments[2],cb.rt,p->parameters[1]->name,false)!=dv)return false;
        return true;
    }
    bool callback_check_target() {
        const auto& cb=callback_;
        const auto& x=cb.call[4];
        const auto& b=*x.body;
        const auto* p=cb.client->templ->head;
        if(b.size!=3)return false;
        const auto* n=expected_id(alloc_condition(slot_declaration(b[0])));
        if(!n||n->global||n->typename_keyword||!n->dependent_qualifier||n->components.size!=2||
           !invoke_component(n->components[0],2)||!invoke_component(n->last(),0)||
           !element_lookup(x.fn->scope,cb.rt,n->components[0].identifier,n->location))return false;
        const auto* check=alloc_tag(cb.rt,n->components[0].identifier);
        const auto& a=n->components[0].arguments;
        const auto* result=projection_type(a[0].type);
        const auto* goal=projection_type(a[1].type);
        const auto* base=check?same_type_base(check,false):nullptr;
        if(!base||!same_type_patterns_.contains(check)||!same_type_patterns_.at(check).partial||
           n->last().identifier!=trivial_copy_value_member(base->templ->pattern)||
           a[0].pack||a[0].expression||a[1].pack||a[1].expression||!goal||!search_word(*goal,TokenKind::KW_BOOL)||
           !result||result->kind!=DeclSpecKind::Decltype||!callback_probe(result->operand))return false;
        const auto* condition=iterator_binary(alloc_condition(slot_declaration(b[1])),TokenKind::OP_LOR);
        const auto* nt=condition?expected_noexcept(condition->right):nullptr;
        if(!nt||!iterator_id(wide_unary(condition->left,TokenKind::OP_LNOT),p->parameters[2]->name)||
           !callback_probe(nt->operand))return false;
        const auto* call=writer_call(inert_return(b[2]),2,nullptr);
        const auto* entry=call?expected_id(call->callee):nullptr;
        if(!entry||entry->global||entry->typename_keyword||entry->components.size!=2||
           !invoke_component(entry->components[0],0)||entry->components[0].identifier!=cb.inherited||
           !callback_name(entry->last(),cb.owner[18].fn->name,x.type[0],true)||
           !callback_forward(call->arguments[0],x,x.type[1])||
           !callback_address(call->arguments[1],cb.call[3].fn->name,x.type[0]))return false;
        return true;
    }
    bool callback_emplace(bool copy) {
        const auto& cb=callback_;
        const auto& m=cb.call[copy?16:15];
        const auto& body=*m.body;
        if(body.size!=(copy?1u:3u))return false;
        const auto* call=writer_call(inert_return(body[copy?0:2]),1,nullptr);
        const auto* n=call?expected_id(call->callee):nullptr;
        const auto* type=m.type[0];
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1)return false;
        const auto* member=cb.call[4].fn->name;
        if(copy)return callback_name(n->last(),member,type)&&iterator_id(call->arguments[0],m.arg[0]);
        const auto* d=iterator_declaration(body[0],DeclKind::Alias);
        const auto* a=d?static_cast<const AliasDecl*>(d):nullptr;
        const auto* b=a?a->declared:nullptr;
        if(!b||!a->name||a->attributes||!b->entity||!b->declared_in||b->declared_in->kind!=ScopeKind::Block||
           b->kind!=BindingKind::TypeAlias||b->entity->kind!=EntityKind::Typedef||b->name!=a->name||
           b->entity->owner!=b->declared_in||b->name==type||b->name==m.arg[0]||b->introduced_by_using||
           b->hidden||b->invisible||b->aligned_alias||!enclosing_scope(m.fn->scope,b->declared_in)||
           !same_type(b->type,b->entity->type)||graph_.names.find(m.fn->owner,b->name))return false;
        const auto* name=transform_name(a->type);
        const auto* drop=transform_named_alias(name,cb.rt);
        if(!drop||!transform_mask(drop,transform_lref|transform_rref)||
           !element_lookup(m.fn->scope,cb.rt,name->last().identifier,name->location)||
           !selector_written_type_arg(name->last().arguments[0],type)||
           !same_type(transform_argument(b->type,drop,transform_member(drop)),HeadOf(m.fn)->parameters[0]->type))
            return false;
        const auto* both=iterator_binary(alloc_condition(slot_declaration(body[1])),TokenKind::OP_LAND);
        const auto* left=both?expected_id(wide_unary(both->left,TokenKind::OP_LNOT)):nullptr;
        const auto* right=both?expected_id(wide_unary(both->right,TokenKind::OP_LNOT)):nullptr;
        const auto* ref=expected_predicate(left,cb.rt,1,type);
        const auto* cv=expected_predicate(right,cb.rt,1,b->name);
        const auto ri=reference_or_patterns_.find(ref);
        const auto ci=unary_predicates_.find(cv);
        const auto* base=cv?same_type_base(cv,false):nullptr;
        if(ri==reference_or_patterns_.end()||ci==unary_predicates_.end()||ci->second.kind!=UnaryPredicateKind::Const||
           !ci->second.partial||!base||left->last().identifier!=trivial_copy_value_member(ri->second.bool_primary)||
           right->last().identifier!=trivial_copy_value_member(base->templ->pattern)||
           !element_lookup(b->declared_in,cb.rt,ref->name,left->location)||
           !element_lookup(b->declared_in,cb.rt,cv->name,right->location)||
           !callback_name(n->last(),member,b->name)||!callback_forward(call->arguments[0],m,type))return false;
        return true;
    }
    bool callback_this(const Expr* e,unsigned i) {
        const auto* call=writer_call(e,0,nullptr);
        return call&&view_keyword(sh_arrow(call->callee,callback_.owner[i].fn->name),TokenKind::KW_THIS);
    }
    bool callback_invoke() {
        const auto& m=callback_.call[17];
        const auto& b=*m.body;
        if(b.size!=4)return false;
        const auto* guard=search_if(b[0]);
        if(!wide_clean_if(guard)||!callback_this(wide_unary(guard->condition.expression,TokenKind::OP_LNOT),16)||
           !view_keyword(inert_return(guard->then_branch),TokenKind::KW_FALSE))return false;
        const Expr* init=nullptr;
        const auto* result=callback_local(m,b[1],init,-1,true,true);
        const auto* call=writer_call(init,4,nullptr);
        if(!result||!call||!callback_this(call->callee,17)||!callback_this(call->arguments[0],16)||
           !iterator_id(callback_store(b[2],m.arg[0]),result)||
           !view_keyword(inert_return(b[3]),TokenKind::KW_TRUE))return false;
        for(unsigned i=1;i<4;++i)if(!iterator_id(call->arguments[i],m.arg[i]))return false;
        return true;
    }
    bool callback_dispatch() {
        const auto& cb=callback_;
        const auto& m=cb.call[3];
        const auto* call=m.body->size==1?writer_call(inert_return((*m.body)[0]),3,nullptr):nullptr;
        const auto* target=call?wide_unary(bare(call->callee),TokenKind::OP_STAR):nullptr;
        if(!call||!iterator_id(callback_source(target,m.type[0],true),m.arg[0]))return false;
        for(unsigned i=0;i<3;++i)if(!iterator_id(call->arguments[i],m.arg[i+1]))return false;
        const auto& conv=*cb.call[12].body;
        const auto* test=conv.size==1?iterator_binary(inert_return(conv[0]),TokenKind::OP_NE):nullptr;
        if(!cb.call[7].body->empty()||!test||!callback_this(test->left,16)||!slot_nullptr(test->right))return false;
        for(unsigned i=0;i<2;++i) {
            const auto& row=cb.call[13+i];
            if(row.body->size!=1)return false;
            const auto* stmt=(*row.body)[0];
            const auto* c=writer_call(i?inert_return(stmt):wide_statement(stmt),i,nullptr);
            const auto* n=c?expected_id(c->callee):nullptr;
            if(!n||n->global||!n->dependent_qualifier||n->typename_keyword||n->components.size!=2||
               !invoke_component(n->components[0],0)||!invoke_component(n->last(),0)||n->components[0].identifier!=cb.inherited||
               n->last().identifier!=cb.owner[29-i].fn->name||(i&&!iterator_id(c->arguments[0],row.arg[0])))return false;
        }
        if(!callback_check_target()||!callback_emplace(false)||!callback_emplace(true)||!callback_invoke())return false;
        return true;
    }

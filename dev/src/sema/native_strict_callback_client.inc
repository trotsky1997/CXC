// SPDX-License-Identifier: Apache-2.0
// A pair of inline adapters performing type-erased callback dispatch.
// A client can consume just one request of the previously proven throwing
// alias and one dependent owner with two occurrences. A third partial,
// guard substitution or construction must be established separately.
    const Type* client_cvref(const Scope* from,const Name* n,const TemplateParameterEntity* p) {
        if(!n||!element_namespace(from,n,callback_.rt,2)||!invoke_component(n->last(),1)||
           !selector_written_type_arg(n->last().arguments[0],p->name))return nullptr;
        const auto* entry=graph_.names.find(callback_.rt,n->last().identifier);
        const auto* b=entry?entry->type:nullptr;
        auto it=transform_forward_aliases_.find(b);
        if(!b||!b->entity||b->entity->kind!=EntityKind::AliasTemplate||it==transform_forward_aliases_.end()||
           !cv_compositions_.contains(it->second)||!cv_compositions_.at(it->second).ref_first)return nullptr;
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        const auto* type=NativeStrictTemplateAudit::existing_alias(analyzer_,alias,p->type);
        const auto* c=analyzer_.existing_unary_class_specialization(it->second,p->type);
        if(!type||!wide_string_form(c,it->second,1,true)||!same_type(c->templ->arguments[0],p->type)||
           !same_type(dependent_member_argument(type,it->second,transform_member(it->second)),p->type)||
           !alias->head||alias->head->alias_requests==UINT8_MAX||
           (clients_.cvref&&clients_.cvref!=alias)||(clients_.value&&!same_type(clients_.value,type)))return nullptr;
        if(clients_.transform&&clients_.transform!=c)return nullptr;
        clients_.transform=c;
        clients_.cvref=alias;
        clients_.value=type;
        return type;
    }
    const NameComponent* client_predicate(const Scope* scope,const Expr* expr,unsigned arity,const ClassEntity*& type,
                                          bool pointer=false) {
        const auto* n=expected_id(expr);
        if(!n||!element_namespace(scope,n,callback_.rt,2,2)||!invoke_component(n->components[2],arity)||
           !invoke_component(n->last(),0))return nullptr;
        const auto& head=n->components[2];
        type=alloc_tag(callback_.rt,head.identifier);
        if(!type)return nullptr;
        if(pointer) {
            auto it=pointer_delegates_.find(type);
            if(it==pointer_delegates_.end()||n->last().identifier!=predicate_value_name(it->second.impl))return nullptr;
        }else if(arity==1) {
            auto it=unary_predicates_.find(type);
            if(it==unary_predicates_.end()||!it->second.partial||it->second.kind!=UnaryPredicateKind::Lvalue||
               n->last().identifier!=predicate_value_name(type))return nullptr;
        }else {
            auto it=same_type_patterns_.find(type);
            if(it==same_type_patterns_.end()||!it->second.partial||n->last().identifier!=predicate_value_name(type))
                return nullptr;
        }
        return &head;
    }
    bool client_guard_key(const ClassEntity* family,const NameComponent& n,const Type* x,const Type* y,
                          unsigned index,bool shared=false) {
        const Type* args[]={x->canonical,y?y->canonical:nullptr};
        const unsigned count=y?2:1;
        const auto* e=NativeStrictTemplateAudit::existing_family(analyzer_,family,args,count);
        const auto* c=e&&e->kind==EntityKind::Class?static_cast<const ClassEntity*>(e):nullptr;
        if(!wide_string_form(c,family,count,true,shared)||c->templ->dependent_repeats!=unsigned(shared)||
           !same_type(c->templ->arguments[0],x)||(y&&!same_type(c->templ->arguments[1],y)))return false;
        if(clients_.guards[index])return shared&&c==clients_.guards[index]&&c->templ->specialization_location!=n.location;
        if(c->templ->specialization_location!=n.location)return false;
        clients_.guards[index]=c;
        return true;
    }
    bool client_condition(const ClassEntity* c,const FunctionEntity* f,const Expr* condition) {
        const auto* both=expected_binary(bare(condition),TokenKind::OP_LAND);
        if(!both)return false;
        const auto* p=HeadOf(f)->parameters[0];
        if(!p||p->owner!=f->template_parameters)return false;
        const auto* s=f->template_parameters;
        for(unsigned i=0;i<2;++i) {
            const ClassEntity* pred=nullptr;
            const auto* n=client_predicate(s,slot_unary(i?both->right:both->left,TokenKind::OP_LNOT),2,pred);
            if(!n)return false;
            const auto& item=n->arguments[0];
            const auto* type=client_cvref(s,item.type?transform_name(item.type):expected_id(item.expression),p);
            const auto& other=n->arguments[1];
            if(!type||item.pack||(item.type&&item.expression)||other.pack)return false;
            const auto* right=i?callback_.call[7].fn->type->params[0]:c->type;
            if(!i) {
                if(!selector_written_type_arg(other,c->name))return false;
            }else {
                const auto* tag=projection_type(other.type);
                if(other.expression||!tag||tag->kind!=DeclSpecKind::Decltype||!tag->operand||
                   tag->operand->kind!=ExprKind::KeywordLiteral||
                   static_cast<const KeywordLiteralExpr*>(tag->operand)->keyword!=TokenKind::KW_NULLPTR)return false;
            }
            if(!client_guard_key(pred,*n,type,right,i?2:unsigned(c==clients_.editor.cls),i==1))return false;
        }
        return true;
    }
    bool client_parser_alias(CallbackAdapter& a,const AliasDecl& alias) {
        const auto* c=a.cls;
        const auto* n=invocation_name(alias.type);
        const auto* cb=callback_.forwarding;
        if(!n||!cb||!element_namespace(c->scope,n,callback_.rt,2)||!invoke_component(n->last(),2)||
           n->last().identifier!=cb->name||cb->head->alias_requests!=1||!same_type(alias.declared->type,cb->type))
            return false;
        const Type* args[2]{};
        for(unsigned i=0;i<2;++i) {
            const auto* p=c->templ->head->parameters[i];
            if(!selector_written_type_arg(n->last().arguments[i],p->name))return false;
            args[i]=p->type->canonical;
        }
        const SpecializationKey key{cb,args,2};
        if(!same_type(NativeStrictTemplateAudit::formed_invoke_result(analyzer_,cb,key),cb->type))return false;
        const auto* d=c->templ->definition->members[1];
        const auto* v=slot_field(c,d,c->members,Access::Private);
        if(!v||v->templ||v->is_constexpr||v->is_inline||v->is_thread_local||v->is_extern||
           c->last_member!=c->members||c->last_member->next||c->members->ordinal||!same_type(v->type,cb->type)||
           graph_.symbol_attributes(v)||graph_.asm_label(v))return false;
        const auto& data=static_cast<const SimpleDecl&>(*d);
        if(data.specifiers.size!=1||!view_named(data.specifiers[0],alias.name)||
           !iterator_name(data.declarators[0].declarator,false))return false;
        a.name=v->name;
        return true;
    }
    bool client_editor_type(const ClassEntity* c,const Name* n,const Scope* scope,const Type* type,bool first) {
        using R=CallbackType;
        const auto* owner=callback_.storage;
        if(!n||!element_namespace(scope,n,owner->owner,3)||!invoke_component(n->last(),1)||
           n->last().identifier!=owner->name||!type||type->kind!=TypeKind::Class||type->cv)return false;
        const auto* selected=ClassOf(type);
        const auto& a=n->last().arguments[0];
        if(!wide_string_form(selected,owner,1,true,true)||selected->templ->dependent_repeats!=1||
           first!=(selected->templ->specialization_location==n->last().location)||
           (!first&&selected!=clients_.storage)||a.pack||a.expression||!a.type)return false;
        const auto* x=selected->templ->arguments[0];
        const auto* d=a.type->declarator;
        if(!d||!d->abstract||d->name||d->suffixes.size!=1||
           !cast_reference_declarator(d->nested,TokenKind::OP_STAR,true,false)||
           !checked_type(x)||x->kind!=TypeKind::Pointer||x->cv||!checked_type(x->element))return false;
        const auto* t=x->element;
        const auto& s=d->suffixes[0];
        const auto* args=s.parameters;
        if(t->kind!=TypeKind::Function||t->param_count!=2||!t->params||t->variadic||t->cv||t->function_cv||
           t->owner||t->ref!=RefQualifier::None||s.kind!=DeclaratorSuffixKind::Function||
           !args||args->parameters.size!=2||args->has_defaults||args->ellipsis||args->c_prototype_star||
           !s.qualifiers.empty()||RequiresClause(&s)||!callback_type(R::Text,c,t->element,a.type->specifiers,d,true))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* p=args->parameters[i];
            const auto* q=p?p->declarator:nullptr;
            if(!p||p->default_argument||p->explicit_object||!q||q->abstract||q->name||q->nested||
               !callback_type(i?R::Input:R::Read,c,t->params[i],p->specifiers,q))return false;
        }
        if(first)clients_.storage=selected;
        return true;
    }
    bool client_alias(CallbackAdapter& a) {
        const auto* c=a.cls;
        const auto* w=c->templ->definition;
        const auto* alias=callback_alias(c,w->members[0]);
        if(!alias||alias->name==text_owner_.alias->name)return false;
        if(!a.editor)return client_parser_alias(a,*alias);
        const auto& b=w->bases[0];
        if(!b.dependent||!b.has_access||b.access!=TokenKind::KW_PRIVATE||b.virtual_first||b.is_virtual||b.pack||
           // The first of the two requests was the dependent base. Check
           // that exact source site and the alias's actual canonical type.
           !client_editor_type(c,b.name,c->templ->definition_parameters,alias->declared->type,true)||
           !client_editor_type(c,invocation_name(alias->type),c->scope,alias->declared->type,false))return false;
        a.name=alias->name;
        return true;
    }
    // The two partials must use the same unmaterialized exception record.
    // This proves only the written empty-invocation guard, not an EH edge.
    bool client_failure(const CallbackMethod& m,const Stmt* stmt) {
        if(!stmt||stmt->kind!=StmtKind::Throw||stmt->selection_init)return false;
        const auto* e=static_cast<const ValueStmt*>(stmt)->value;
        if(!e||e->facts||e->kind!=ExprKind::FunctionalCast)return false;
        const auto& x=static_cast<const FunctionalCastExpr&>(*e);
        if(x.compound_type||x.aggregate||!x.arguments.empty()||!x.braced||x.braced->designators||x.braced->facts||!x.braced->elements.empty()||
           x.type.size!=1||x.type[0].kind!=DeclSpecKind::Name)return false;
        const auto* n=x.type[0].name;
        if(!plain_name(n)||n->qualified()||n->typename_keyword)return false;
        const auto* owner=clients_.primary->owner;
        const auto* entry=graph_.names.find(owner,n->last().identifier);
        const auto* tag=entry&&entry->tag==entry->type&&!entry->value?entry->tag:nullptr;
        if(!tag||tag->introduced_by_using||tag->hidden||tag->invisible||!tag->entity||
           tag->entity->kind!=EntityKind::Class||tag->declared_in!=owner)return false;
        const auto* leaf=static_cast<const ClassEntity*>(tag->entity);
        if(leaf->owner!=owner||leaf->base_count!=1||leaf->member_count||!leaf->polymorphic||
           !leaf->bases||!leaf->bases->base||leaf->bases->is_virtual||leaf->bases->access!=Access::Public||
           leaf->bases->base->kind!=EntityKind::Class||!interfaces_.contains(leaf)||
           !interfaces_.contains(static_cast<const ClassEntity*>(leaf->bases->base))||
           (clients_.failure&&clients_.failure!=leaf)||
           !element_lookup(m.fn->scope,owner,n->last().identifier,n->location))return false;
        clients_.failure=leaf;
        return true;
    }
    bool client_live_test(const CallbackAdapter& a) {
        using K=TokenKind;
        const auto& rows=a.method;
        const auto& m=rows[a.editor?10:11];
        if(!rows[4].body->empty()||m.body->size!=1)return false;
        const auto* v=inert_return((*m.body)[0]);
        if(a.editor) {
            const auto* test=iterator_binary(v,K::OP_NE);
            return test&&callback_this(test->left,16)&&slot_nullptr(test->right);
        }
        for(unsigned i=5;i<=6;++i) {
            if(!rows[i].body->empty())return false;
            const auto* e=sh_init(rows[i].fn,0,1,a.name);
            if(!e||!iterator_id(wide_member(i==6?opt_forwarded(rows[i].fn,e,true):e,a.name),rows[i].arg[0]))return false;
        }
        if(!v||v->kind!=ExprKind::Cast||v->facts)return false;
        const auto& x=static_cast<const CastExpr&>(*v);
        const auto* t=projection_type(x.type);
        return x.cast==K::KW_STATIC_CAST&&t&&search_word(*t,K::KW_BOOL)&&iterator_id(x.operand,a.name);
    }
    bool client_run(const CallbackAdapter& a) {
        using K=TokenKind;
        const auto& m=a.method[a.editor?11:12];
        const auto& b=*m.body;
        if(b.size!=(a.editor?2u:3u))return false;
        const auto* cond=search_if(b[!a.editor]);
        if(!wide_clean_if(cond)||!client_failure(m,cond->then_branch))return false;
        const auto* test=wide_unary(cond->condition.expression,K::OP_LNOT);
        if(a.editor) {
            const auto& inv=a.method[1];
            if(inv.body->size!=1)return false;
            const auto* call=writer_call(inert_return((*inv.body)[0]),1,nullptr);
            const auto* source=call?wide_unary(bare(call->callee),K::OP_STAR):nullptr;
            const auto* emit=writer_call(inert_return(b[1]),2,nullptr);
            return call&&iterator_id(callback_source(source,inv.type[0],true),inv.arg[0])&&
                iterator_id(call->arguments[0],inv.arg[1])&&callback_this(test,16)&&
                emit&&callback_this(emit->callee,17)&&callback_this(emit->arguments[0],16)&&
                iterator_id(emit->arguments[1],m.arg[0]);
        }
        const auto* d=static_cast<const SimpleDecl*>(iterator_declaration(b[0],DeclKind::Simple));
        if(!d||d->attributes||d->decomposition||d->specifiers.size!=1||!search_word(d->specifiers[0],K::KW_BOOL)||
           d->declarators.size!=1||b[0]->selection_init)return false;
        const auto& x=d->declarators[0];
        const auto* v=writer_variable(&x,false);
        const auto* op=sh_call(test,callback_.call[17].fn->name,4,a.name);
        if(!v||!op||!v->defined||v->templ||v->is_inline||v->uninitialized||v->init_capture||
           !pair_bool(v->type)||!iterator_name(x.declarator,false)||!expected_param_name(x.declarator->name,v->name)||
           graph_.names.find(m.fn->scope,v->name)||graph_.names.find(a.cls->scope,v->name)||
           clients_.failure->name==v->name||!enclosing_scope(m.fn->scope,v->owner)||
           !view_keyword(x.initializer->expression,K::KW_FALSE)||
           !iterator_id(inert_return(b[2]),v->name)||!iterator_id(op->arguments[0],v->name))return false;
        for(unsigned i=0;i<3;++i)if(!iterator_id(op->arguments[i+1],m.arg[i]))return false;
        return true;
    }
    bool client_spelling_guard(const CallbackAdapter& a,const Scope* scope,const Identifier* id,const Expr* e) {
        using K=TokenKind;
        const auto* both=iterator_binary(e,K::OP_LAND);
        if(!both||!exchange_trait(both->left,id,GnuTrait::IsClass))return false;
        const ClassEntity* same=nullptr;
        const auto* test=client_predicate(scope,both->right,2,same);
        if(!test||!text_owner_.alias||!selector_written_type_arg(test->arguments[1],text_owner_.alias->name))return false;
        const auto& arg=test->arguments[0];
        const auto* x=projection_type(arg.type);
        if(arg.pack||arg.expression||!x||x->kind!=DeclSpecKind::Decltype||!x->operand)return false;
        const auto* call=writer_call(x->operand,1,nullptr);
        const auto* cv=call?expected_written_declval(call->callee,callback_.rt,id,true):nullptr;
        const auto* item=call?writer_call(call->arguments[0],0,nullptr):nullptr;
        const auto* n=item?expected_id(item->callee):nullptr;
        if(!cv||!n||!element_namespace(scope,n,callback_.rt,2)||!invoke_component(n->last(),1)||
           n->last().identifier!=cv->name)return false;
        const auto& what=n->last().arguments[0];
        const auto* t=what.type;
        const auto* d=t?t->declarator:nullptr;
        if(what.pack||what.expression||!d||!d->abstract||d->name||d->nested||d->attributes||
           d->pack!=PackPosition::None||d->c_prototype_star||d->c_nested_type_attributes||
           !d->suffixes.empty()||d->pointers.size!=2||t->specifiers.size!=2||
           !search_word(t->specifiers[0],K::KW_CONST)||
           !view_named(t->specifiers[1],a.cls->templ->head->parameters[0]->name))return false;
        for(unsigned i=0;i<2;++i) {
            const auto& p=d->pointers[i];
            if(p.kind!=(i?K::OP_AMP:K::OP_STAR)||p.alternative||p.class_name||p.atomic||!p.cv.empty())return false;
        }
        clients_.result=same;
        clients_.query=x->operand;
        clients_.location=test->location;
        return true;
    }
    bool client_adopt(const CallbackAdapter& a,const CallbackMethod& m,const Identifier* id,const Stmt* stmt,bool copy) {
        if(!stmt||stmt->selection_init)return false;
        const auto* e=wide_statement(stmt);
        if(!a.editor) {
            const auto* op=sh_call(e,callback_.call[copy?16:15].fn->name,1,a.name);
            if(!op)return false;
            return copy?iterator_id(op->arguments[0],m.arg[0]):callback_forward(op->arguments[0],m,m.type[0]);
        }
        const auto* call=writer_call(e,2,nullptr);
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!n||n->global||n->typename_keyword||n->components.size!=2||!invoke_component(n->components[0],0)||
           n->components[0].identifier!=a.name||!callback_name(n->last(),callback_.owner[18].fn->name,id,true)||
           !callback_address(call->arguments[1],a.method[1].fn->name,id))return false;
        const auto* x=call->arguments[0];
        if(!copy)return callback_forward(x,m,m.type[0]);
        if(!x||x->kind!=ExprKind::Cast||x->facts)return false;
        const auto& cast=static_cast<const CastExpr&>(*x);
        return cast.cast==TokenKind::KW_STATIC_CAST&&expected_written_ref(cast.type,id,true)&&
            iterator_id(cast.operand,m.arg[0]);
    }
    bool client_construct(const CallbackAdapter& a) {
        const auto& m=a.method[a.editor?9:10];
        const auto& b=*m.body;
        if(b.size!=3)return false;
        const auto* decl=iterator_declaration(b[0],DeclKind::Alias);
        const auto* alias=decl?static_cast<const AliasDecl*>(decl):nullptr;
        const auto* x=alias?alias->declared:nullptr;
        const auto* h=HeadOf(m.fn)->parameters[0];
        if(!x||x->kind!=BindingKind::TypeAlias||!alias->name||x->name!=alias->name||alias->attributes||
           x->introduced_by_using||x->hidden||x->invisible||x->aligned_alias||!x->entity||
           x->entity->kind!=EntityKind::Typedef||x->entity->name!=x->name||x->entity->owner!=x->declared_in||
           !x->declared_in||x->declared_in->kind!=ScopeKind::Block||!enclosing_scope(m.fn->scope,x->declared_in)||
           !same_type(x->type,x->entity->type)||x->name==m.arg[0]||x->name==m.type[0]||
           !callback_unshadowed(a.cls->scope,x->name,false)||
           !same_type(x->type,client_cvref(m.fn->scope,transform_name(alias->type),h)))return false;
        const auto* entry=graph_.names.find(x->declared_in,x->name);
        if(!entry||entry->type!=x||entry->value||entry->functions||entry->tag)return false;
        const auto* test=alloc_condition(slot_declaration(b[1]));
        if(a.editor) {
            if(!client_spelling_guard(a,x->declared_in,x->name,test))return false;
        }else {
            const ClassEntity* pred=nullptr;
            const auto* guard=client_predicate(x->declared_in,slot_unary(test,TokenKind::OP_LNOT),1,pred,true);
            if(!guard||!selector_written_type_arg(guard->arguments[0],x->name)||
               !client_guard_key(pred,*guard,x->type,nullptr,3))return false;
        }
        if(b[2]->kind!=StmtKind::If)return false;
        const auto& q=static_cast<const IfStmt&>(*b[2]);
        if(!q.is_constexpr||q.constexpr_value||q.consteval_kind!=IfStmt::Consteval::None||
           q.condition.declaration||!q.then_branch||!q.else_branch)return false;
        const ClassEntity* pred=nullptr;
        const auto* guard=client_predicate(x->declared_in,q.condition.expression,1,pred);
        if(!guard||!selector_written_type_arg(guard->arguments[0],m.type[0])||
           !client_guard_key(pred,*guard,h->type,nullptr,4,true))return false;
        if(!client_adopt(a,m,x->name,q.then_branch,true)||!client_adopt(a,m,x->name,q.else_branch,false))return false;
        return true;
    }
    // Reconcile the deferred decltype expression without evaluating the
    // callable, constructing a spelling, or invoking the exception ABI.
    bool client_key(const ClassEntity* target,const SpecializationKey& key) {
        if(!clients_.primary||!target||!target->templ)return true;
        const auto* f=target->templ;
        for(unsigned i=0;i<5;++i)if(clients_.guards[i]==target) {
            const unsigned bit=1u<<i;
            if(clients_.mask&bit||f->pattern!=key.primary||f->arguments!=key.arguments||
               f->argument_count!=key.count||f->dependent_repeats!=unsigned(i==2||i==4))return false;
            clients_.mask|=bit;
        }
        if(clients_.transform==target) {
            if((clients_.mask&64)||key.primary!=f->pattern||key.arguments!=f->arguments||key.count!=1||
               f->dependent_repeats||f->specialization_location)return false;
            clients_.mask|=64;
        }
        if(key.primary!=clients_.result||f->specialization_location!=clients_.location)return true;
        if((clients_.mask&32)||!wide_string_form(target,clients_.result,2,true)||
           key.count!=2||f->arguments!=key.arguments||!same_type(key.arguments[1],text_owner_.narrow->type))return false;
        const auto* t=key.arguments[0];
        if(!t||t->kind!=TypeKind::TemplateParameter||!t->entity||t->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* p=static_cast<const TemplateParameterEntity*>(t->entity);
        const auto* method=clients_.editor.method[9].fn;
        if(!method||!method->scope||p->non_type||p->pack||p->template_template||p->pending||
           p->qualifier||p->canonical!=p||!same_type(p->type,t)||p->expression!=clients_.query||
           !p->expression_scope||!enclosing_scope(method->scope,p->expression_scope))return false;
        clients_.mask|=32;
        return true;
    }
    bool client_constraint(const ClassEntity* c,const FunctionEntity* f,const TemplateDecl& td) {
        const auto* h=HeadOf(f);
        const auto* s=f->template_parameters;
        const auto* q=NativeStrictTemplateAudit::dormant_condition(analyzer_,h);
        if(!q||q->trailing||q->normalized||q->normalization_state!=FactState::NotStarted||q->type_constraint_count||
           q->definition!=TemplateConstraint(td)||q->head!=h||!clients_.constraints.insert(q).second||
           !h->parameters||!h->parameters[0]||!s||s->directives||s->parent!=c->scope||
           !selector_type_head(td.parameters->parameters[0],h->parameters[0],s,0,false,
               h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr))return false;
        return client_condition(c,f,q->definition);
    }
    bool client_methods(CallbackAdapter& a) {
        using R=CallbackType;
        auto check=[&](unsigned i,R result,R x=R::None,R y=R::None,R z=R::None) {
            return callback_method(false,i,result,x,y,z,R::None,&a);
        };
        if(!check(3,R::Void)||!check(4,R::Void,R::Null)||!check(5,R::Void,R::Other)||!check(6,R::Void,R::Move)||
           !check(7,R::Self,R::Other)||!check(8,R::Self,R::Move))return false;
        if(a.editor)return check(1,R::Text,R::Read,R::Input)&&check(9,R::Void,R::Forward)&&
            check(10,R::Bool)&&check(11,R::Text,R::Input);
        return check(9,R::Void)&&check(10,R::Void,R::Forward)&&check(11,R::Bool)&&
            check(12,R::Bool,R::Int,R::Event,R::Context);
    }
    bool client_forward(const TemplateDecl& td,const Scope* home,const DeclSpecifier& spec) {
        using K=TokenKind;
        if(clients_.primary||spec.keyword!=K::KW_CLASS||!plain_name(spec.name)||spec.name->qualified()||
           spec.name->typename_keyword||td.parameters->parameters.size!=1)return false;
        const auto* c=alloc_tag(home,spec.name->last().identifier);
        const auto* f=c?c->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        if(!h||h->count!=1||!h->parameters||!h->parameters[0]||f->role!=TemplateRole::Template||f->definition||
           f->pattern||f->partial||f->definition_parameters||!f->partials||f->partial_positions||f->arguments||
           f->argument_count||f->explicit_instantiation||f->explicit_specialization||f->extern_instantiation||
           f->alias_stand_in||f->definition_state!=FactState::NotStarted||c->key!=K::KW_CLASS||c->scope||
           c->complete||c->anonymous||c->layout!=FactState::NotStarted||!checked_type(c->type)||c->type->cv||
           c->owner!=home||ClassOf(c->type)!=c||!probe_head(td,h,h->parameters[0]->owner,home))return false;
        auto* candidate=f->partials;
        for(unsigned i=0;i<2;++i) {
            if(!candidate||!candidate->templ||!candidate->templ->arguments||candidate->templ->argument_count!=1||
               !candidate->templ->arguments[0]||candidate->templ->arguments[0]->kind!=TypeKind::Function)return false;
            candidate=candidate->templ->next_partial;
        }
        clients_.primary=c;
        return true;
    }
    bool client_signature(const ClassEntity* c,const TemplateArgument& a,bool editor) {
        using R=CallbackType;
        const auto* type=c->templ->arguments[0];
        const auto* id=a.type;
        const auto* d=id?id->declarator:nullptr;
        if(a.pack||a.expression||!d||d->name||!d->abstract||d->nested||d->suffixes.size!=1||
           !checked_type(type)||type->kind!=TypeKind::Function||type->cv||type->function_cv||type->variadic||
           type->ref!=RefQualifier::None||type->owner||!type->params||type->param_count!=(editor?1u:3u)||
           !callback_type(editor?R::Text:R::Bool,c,type->element,id->specifiers,d,true))return false;
        const auto& suffix=d->suffixes[0];
        const auto* h=suffix.parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||!suffix.qualifiers.empty()||RequiresClause(&suffix)||
           !h||h->has_defaults||h->ellipsis||h->c_prototype_star||h->parameters.size!=type->param_count)return false;
        const R args[]={editor?R::Input:R::Int,R::Event,R::Context};
        for(unsigned i=0;i<type->param_count;++i) {
            const auto* p=h->parameters[i];
            if(!p||p->explicit_object||p->default_argument||(p->declarator&&
               (p->declarator->abstract||p->declarator->name||p->declarator->nested))||
               !callback_type(args[i],c,type->params[i],p->specifiers,p->declarator))return false;
        }
        return true;
    }
    bool callback_client(const TemplateDecl& td,const Scope* home,const DeclSpecifier& s) {
        if(!text_owner_.narrow||!text_owner_.alias||home!=text_owner_.narrow->owner||!step(td.location))return false;
        if(s.kind==DeclSpecKind::Elaborated)return client_forward(td,home,s);
        const auto* w=s.kind==DeclSpecKind::Class?s.class_specifier:nullptr;
        if(!w||!clients_.primary||!w->name||w->name->global||w->name->dependent_qualifier||w->name->typename_keyword||
           w->name->components.size!=1||!invoke_component(w->name->last(),1)||
           w->name->last().identifier!=clients_.primary->name||w->key!=TokenKind::KW_CLASS||
           w->storage||w->attributes||w->final||w->pack||!w->members.size)return false;
        const bool editor=w->members.size==12;
        auto& a=editor?clients_.editor:clients_.parser;
        const auto* c=selector_definition(w,td.location);
        const auto* f=c?c->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        if(a.cls||!h||h->count!=(editor?1u:2u)||!h->parameters||!c->scope||c->scope->entity!=c||
           w->members.size!=(editor?12u:13u)||!slot_public(w->members[2])||
           f->role!=TemplateRole::Partial||f->pattern!=clients_.primary||!f->arguments||f->argument_count!=1||
           f->definition!=w||f->definition_state!=FactState::NotStarted||f->alias_stand_in||f->partial||
           f->explicit_instantiation||f->explicit_specialization||f->extern_instantiation||
           !f->definition_parameters||c->scope->parent!=f->definition_parameters||c->scope->directives||
           !shape_pattern_head(td,h,f->definition_parameters,home,home)||
           c->owner!=home||c->key!=w->key||c->name!=clients_.primary->name||c->member_count!=unsigned(!editor)||
           !checked_type(c->type)||ClassOf(c->type)!=c||!c->complete||c->anonymous||c->dynamic||c->polymorphic||
           !c->has_conversion_functions||c->inherits_constructors||!c->user_declared_constructor||
           c->members_initialized||c->pack||c->packed||c->may_alias||c->alignment_request||
           c->bases||c->base_count||c->dependent_bases!=editor||w->has_base_clause!=editor||
           w->bases.size!=unsigned(editor)||c->layout!=FactState::NotStarted||
           !client_signature(c,w->name->last().arguments[0],editor))return false;
        a.cls=c;
        a.editor=editor;
        if(!client_methods(a)||!client_alias(a)||!client_live_test(a)||
           !client_run(a)||!client_construct(a))return false;
        a.ready=true;
        return true;
    }
    bool client_finish() {
        if(!clients_.primary)return !callback_.forwarding->head->alias_requests;
        const auto& x=clients_;
        if(!x.editor.ready||!x.parser.ready||x.primary->templ->partials!=x.parser.cls||
           x.parser.cls->templ->next_partial!=x.editor.cls||x.editor.cls->templ->next_partial||
           !x.key||x.mask!=127||!x.failure||!x.cvref||!x.storage||x.constraints.size()!=2||
           // Each constructor names the cv/ref projection twice in its
           // constraint and once in a local alias. Other declarations may
           // use the same public transform. No extra callback alias is shared.
           x.cvref->head->alias_requests<6||callback_.forwarding->head->alias_requests!=1||
           !NativeStrictTemplateAudit::dormant_constraints(analyzer_,budget_,x.constraints))return false;
        out_.lookup_identity_checks+=9;
        return true;
    }

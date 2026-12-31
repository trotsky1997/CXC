// SPDX-License-Identifier: Apache-2.0
// Resolve each earlier member operation in the same aggregate and with
// matching object cv. None of these dependent bodies is callable here.
    struct ExtentMethod {
        const FunctionEntity* f;
        ExtentRecord::Form result;
        const Identifier* argument;
        bool cv;
    };
    bool extent_signature(ExtentRecord& r,const FunctionDecl& d,ExtentMethod& m) {
        using R=ExtentRecord;
        const auto* c=r.cls;
        const auto* f=m.f;
        const auto* fn=d.declarator;
        const auto* attr=d.attributes;
        if(attr&&(attr->next||attr->kind!=AttributeKind::Nodiscard||attr->expression||attr->pack||
                  attr->gnu||attr->on_type||attr->on_class||!attr->standard))return false;
        const ConstraintPredicate* constraint=nullptr;
        if(!f||!inert_record_member(c,d.declared,f,d.location,false,f->nothrow)||f->constructor||
           f->destructor||f->templated||HeadOf(f)||f->template_parameters||f->body!=&d.body||
           f->contracts||f->explicit_object||f->demand_mark||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,constraint)||constraint||
           d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||!fn||fn->attributes||fn->abstract||fn->nested||
           fn->pack!=PackPosition::None||!fn->pointers.empty()||fn->suffixes.size!=1||
           fn->c_prototype_star||fn->c_nested_type_attributes||
           !fn->name||fn->name->qualified()||fn->name->components.size!=1||
           !d.body.body||d.body.try_block||d.body.ctor_initializer||d.body.reserved_call)return false;
        const auto& name=fn->name->last();
        if(f->is_operator) {
            if(name.kind!=NameComponentKind::Operator||name.op!=TokenKind::OP_LSQUARE||
               name.op!=f->operator_token||name.has_arguments||name.template_keyword||name.alternative)return false;
        }else if(!probe_name(fn,d.declared,c->scope,true))return false;
        const auto* t=f->type;
        const auto* sig=f->signature;
        if(!checked_type(t)||t->kind!=TypeKind::Function||t->cv||(t->function_cv&~kConst)||t->variadic||
           t->param_count>1||!checked_type(t->element)||!checked_type(sig)||sig->kind!=TypeKind::Function||
           sig->function_cv!=t->function_cv||!sig->element||!IsVoid(sig->element)||sig->param_count!=t->param_count)
            return false;
        m.cv=t->function_cv==kConst;
        const auto& sp=d.specifiers[1];
        if(sp.kind==DeclSpecKind::Name&&plain_name(sp.name)&&!sp.name->qualified()) {
            const auto* id=sp.name->last().identifier;
            const auto it=r.aliases.find(id);
            const auto* entry=graph_.names.find(c->scope,id);
            if(it==r.aliases.end()||!entry||!entry->type||!same_type(t->element,entry->type->type))return false;
            m.result=it->second;
        }else if(sp.kind==DeclSpecKind::Keyword&&sp.keyword==TokenKind::KW_BOOL&&
                 scalar(t->element)&&t->element->fundamental==FundamentalType::Bool)m.result=R::Empty;
        else if(sp.kind==DeclSpecKind::Keyword&&sp.keyword==TokenKind::KW_VOID&&IsVoid(t->element))m.result=R::Void;
        else return false;
        const auto& suffix=fn->suffixes[0];
        const auto* params=f->parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=unsigned(m.cv)+f->nothrow||
           suffix.parameters!=params||!params||params->parameters.size!=t->param_count||params->ellipsis||params->has_defaults)
            return false;
        if(m.cv&&(suffix.qualifiers[0].kind!=FunctionQualifierKind::Cv||
                  suffix.qualifiers[0].token!=TokenKind::KW_CONST))return false;
        if(f->nothrow&&(suffix.qualifiers[m.cv].kind!=FunctionQualifierKind::Noexcept||
                       suffix.qualifiers[m.cv].has_operand||suffix.qualifiers[m.cv].noexcept_operand))return false;
        const auto* scope=f->scope;
        const auto* block=scope?scope->children:nullptr;
        if(!scope||scope->kind!=ScopeKind::Function||scope->entity!=f||scope->parent!=c->scope||scope->directives||
           !block||block->kind!=ScopeKind::Block||block->parent!=scope||block->next_sibling||block->bindings||block->directives)
            return false;
        if(!t->param_count)return !scope->bindings;
        const auto* arg=params->parameters[0];
        if(!arg||arg->default_argument||arg->explicit_object||!arg->declarator||!t->params||!sig->params||
           !same_type(t->params[0],sig->params[0]))return false;
        const auto* type=t->params[0];
        if(m.result==R::Void) {
            if(arg->specifiers.size!=2||arg->specifiers[0].kind!=DeclSpecKind::Keyword||
               arg->specifiers[0].keyword!=TokenKind::KW_CONST||arg->specifiers[1].kind!=DeclSpecKind::Name||
               !expected_param_name(arg->specifiers[1].name,r.element->name)||
               !cast_reference_declarator(arg->declarator,TokenKind::OP_AMP,false,false)||
               type->kind!=TypeKind::LValueReference||type->cv||!checked_type(type->element)||type->element->cv!=kConst||
               !same_type(type->element->unqualified,r.element->type))return false;
        }else {
            if(arg->specifiers.size!=1||arg->specifiers[0].kind!=DeclSpecKind::Name||
               !plain_name(arg->specifiers[0].name)||arg->specifiers[0].name->qualified()||
               !iterator_name(arg->declarator,false)||!same_type(type,r.extent->value_type))return false;
            const auto it=r.aliases.find(arg->specifiers[0].name->last().identifier);
            if(it==r.aliases.end()||it->second!=R::Size)return false;
        }
        m.argument=arg->declarator->name->last().identifier;
        return m.argument!=r.field&&m.argument!=r.extent->name&&m.argument!=r.element->name&&
            !graph_.names.find(c->scope,m.argument)&&exchange_parameter(scope,scope->bindings,m.argument,type)&&
            scope->bindings->dependent==(m.result==R::Void)&&!scope->bindings->next;
    }
    static bool extent_call(const ExtentRecord& r,const ExtentMethod& m,const Expr* expr,ExtentRecord::Operation operation) {
        if(!expr||expr->kind!=ExprKind::Call||expr->facts)return false;
        const auto* call=static_cast<const CallExpr*>(expr);
        if(!call->arguments.empty())return false;
        for(const auto& [f,role]:r.methods)
            if(role==operation&&f->type->function_cv==m.f->type->function_cv&&iterator_id(call->callee,f->name))return true;
        return false;
    }
    static bool extent_size_if(const IfStmt* test,const Identifier* name) {
        return test&&test->is_constexpr&&test->consteval_kind==IfStmt::Consteval::None&&!test->constexpr_value&&
            !test->condition.declaration&&iterator_id(test->condition.expression,name)&&test->then_branch;
    }
    static bool extent_test(const Expr* expr,const Identifier* name,TokenKind op,std::string_view value) {
        const auto* b=iterator_binary(expr,op);
        return b&&iterator_id(b->left,name)&&iterator_literal(b->right,value);
    }
    static ExtentRecord::Operation extent_pointer(const ExtentRecord& r,const ExtentMethod& m,const Stmt* s) {
        using R=ExtentRecord;
        if(m.result!=(m.cv?R::ConstPointer:R::Pointer))return R::None;
        if(s&&s->kind==StmtKind::If) {
            const auto* test=static_cast<const IfStmt*>(s);
            if(!extent_size_if(test,r.extent->name)||!test->else_branch)return R::None;
            const auto* yes=inert_return(test->then_branch);
            const auto* no=inert_return(test->else_branch);
            if(iterator_id(yes,r.field)&&no&&!no->facts&&no->kind==ExprKind::KeywordLiteral&&
               static_cast<const KeywordLiteralExpr*>(no)->keyword==TokenKind::KW_NULLPTR)return R::Data;
            const auto* plus=iterator_binary(yes,TokenKind::OP_PLUS);
            if(plus&&extent_call(r,m,plus->left,R::Data)&&iterator_id(plus->right,r.extent->name)&&
               extent_call(r,m,no,R::Data))return R::Last;
            return R::None;
        }
        const auto* expr=inert_return(s);
        return extent_call(r,m,expr,R::Data)||extent_call(r,m,expr,R::Last)?R::View:R::None;
    }
    static bool extent_element(const ExtentRecord& r,const ExtentMethod& m,const Expr* e,const Identifier* id) {
        if(!e||e->kind!=ExprKind::Subscript||e->facts)return false;
        const auto& sub=static_cast<const SubscriptExpr&>(*e);
        return !sub.extended_subscript&&sub.multi_arguments.empty()&&iterator_id(sub.index,id)&&
            extent_call(r,m,sub.base,ExtentRecord::Data);
    }
    static bool extent_boundary(const ExtentRecord& r,const ExtentMethod& m,const Expr* e) {
        if(!e||e->kind!=ExprKind::Subscript||e->facts)return false;
        const auto& sub=static_cast<const SubscriptExpr&>(*e);
        const auto* base=bare(sub.base);
        if(sub.extended_subscript||!sub.multi_arguments.empty()||!base||base->kind!=ExprKind::Unary||base->facts)return false;
        const auto& object=static_cast<const UnaryExpr&>(*base);
        if(object.op!=TokenKind::OP_STAR||!object.operand||object.operand->kind!=ExprKind::KeywordLiteral||
           object.operand->facts||static_cast<const KeywordLiteralExpr*>(object.operand)->keyword!=TokenKind::KW_THIS)return false;
        bool found=false;
        for(const auto& [f,role]:r.methods)
            if(role==ExtentRecord::Index&&f->type->function_cv==m.f->type->function_cv)found=true;
        if(!found)return false;
        if(iterator_literal(sub.index,"0"))return true;
        if(!sub.index||sub.index->kind!=ExprKind::Conditional||sub.index->facts)return false;
        const auto& last=static_cast<const ConditionalExpr&>(*sub.index);
        return iterator_id(last.condition,r.extent->name)&&iterator_literal(last.else_expr,"0")&&
            extent_test(last.then_expr,r.extent->name,TokenKind::OP_MINUS,"1");
    }
    // Shared counted loop proof for mutation and comparison declarations.
    const Identifier* extent_iteration(const FunctionEntity* f,const TemplateParameterEntity* extent,
                                       const ForStmt& loop,const ExtentRecord* r) {
        if(!loop.init_declaration||loop.init_declaration->kind!=DeclKind::Simple||loop.init_expression||
           !loop.condition||loop.condition->declaration||!loop.iteration||loop.iteration->kind!=ExprKind::Unary||
           loop.iteration->facts||!loop.body)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*loop.init_declaration);
        if(d.attributes||d.decomposition||d.specifiers.size!=1||d.specifiers[0].kind!=DeclSpecKind::Name||
           !plain_name(d.specifiers[0].name)||d.specifiers[0].name->qualified()||d.declarators.size!=1)return nullptr;
        const auto* type=d.specifiers[0].name;
        if(r) {
            const auto alias=r->aliases.find(type->last().identifier);
            if(alias==r->aliases.end()||alias->second!=ExtentRecord::Size)return nullptr;
        }else if(!sequence_index_type(type,f->scope,f->owner,f->definition_ordinal,
                                      extent->value_type,IndexKind::Storage))return nullptr;
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        if(!v||!v->name||!v->owner||v->owner->kind!=ScopeKind::Block||v->is_static||v->is_extern||v->is_thread_local||
           v->is_constexpr||v->member||v->structured_binding||v->constructor||v->c_scope_cleanup||
           b->next||b->declared_in!=v->owner||b->kind!=BindingKind::Variable||b->name!=v->name||
           v->owner->bindings!=b||v->owner->directives||!enclosing_scope(f->scope,v->owner)||
           !same_type(b->type,v->type)||!same_type(b->type,extent->value_type)||
           !iterator_name(x.declarator,false)||x.declarator->name->last().identifier!=v->name||
           !x.initializer||x.initializer->kind!=InitializerKind::Assign||!x.initializer->arguments.empty()||
           !iterator_literal(x.initializer->expression,"0"))return nullptr;
        const auto* entry=graph_.names.find(v->owner,v->name);
        if(!entry||entry->value!=b||v->name==extent->name||graph_.names.find(f->scope,v->name)||
           graph_.names.find(f->scope->parent,v->name)||(r&&v->name==r->element->name))return nullptr;
        const auto* condition=iterator_binary(loop.condition->expression,TokenKind::OP_LT);
        const auto& advance=static_cast<const UnaryExpr&>(*loop.iteration);
        if(!condition||!iterator_id(condition->left,v->name)||!iterator_id(condition->right,extent->name)||
           advance.op!=TokenKind::OP_INC||!iterator_id(advance.operand,v->name))return nullptr;
        return v->name;
    }
    bool extent_fill(const ExtentRecord& r,const ExtentMethod& m,const Stmt* s) {
        if(!s||s->kind!=StmtKind::If)return false;
        const auto* test=static_cast<const IfStmt*>(s);
        if(!extent_size_if(test,r.extent->name)||test->else_branch||test->then_branch->kind!=StmtKind::For)return false;
        const auto& loop=static_cast<const ForStmt&>(*test->then_branch);
        const auto* index=extent_iteration(m.f,r.extent,loop,&r);
        if(!index||loop.body->kind!=StmtKind::Expression||
           static_cast<const ExpressionStmt*>(loop.body)->contract_assertion)return false;
        const auto* update=iterator_binary(iterator_statement(loop.body),TokenKind::OP_ASS,ExprKind::Assign);
        return update&&extent_element(r,m,update->left,index)&&iterator_id(update->right,m.argument);
    }
    // This expression is accepted only as the failure arm of the exact
    // test index >= extent. The independently proved exception interface
    // must supply an explicit const char* constructor. interfaces_.finish()
    // rejects all constructor demands, including ones from other definitions.
    // Do not attribute a separate definition's demand to this member body.
    bool extent_failure(const ExtentRecord& r,const ExtentMethod& m,const Stmt* arm) {
        if(!arm||arm->kind!=StmtKind::Throw)return false;
        const auto* v=static_cast<const ValueStmt*>(arm)->value;
        if(!v||v->kind!=ExprKind::FunctionalCast||v->facts)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*v);
        if(cast.compound_type||cast.compound_storage||cast.compound_static||cast.list()||cast.arguments.size!=1||
           cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name)return false;
        const auto* text=cast.arguments[0];
        if(!text||text->kind!=ExprKind::Literal||text->facts)return false;
        const auto& literal=static_cast<const LiteralExpr&>(*text);
        // A deferred token need not carry decoded string storage. Admit only
        // one nonempty ordinary ASCII literal with no escapes or suffixes.
        const auto& s=literal.spelling;
        if(literal.floating||literal.bit_int||literal.imaginary||!s.text||s.length<3||s.length>258||s.text[0]!='"'||s.text[s.length-1]!='"')
            return false;
        for(unsigned i=1;i+1<s.length;++i)
            if(s.text[i]<32||s.text[i]>126||s.text[i]=='"'||s.text[i]=='\\')return false;
        const auto* n=cast.type[0].name;
        if(!plain_name(n)||n->global||n->typename_keyword||n->components.size>2)return false;
        const auto* from=m.f->scope->children;
        const auto limit=r.cls->templ->definition_ordinal;
        const auto* target=n->qualified()?direct_child_namespace(graph_.global,n->components[0]):r.cls->owner;
        if(!isolated_at(target,limit))return false;
        if(n->qualified()) {
            if(!element_namespace(from,n,target,1,1,limit))return false;
        }else if(!element_lookup(from,target,n->last().identifier,n->location,limit))return false;
        const auto* e=graph_.names.find(target,n->last().identifier);
        const auto* b=e?e->type:nullptr;
        if(!b||b!=e->tag||e->value||b->kind!=BindingKind::Type||b->introduced_by_using||b->invisible||
           !b->entity||b->entity->kind!=EntityKind::Class||b->declared_in!=target||!b->ordinal||b->ordinal>=limit)
            return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        if(!interfaces_.contains(c)||c->owner!=target||!c->scope||c->base_count!=1||!c->polymorphic)return false;
        bool found=false;
        for(const auto* entry=c->scope->bindings;entry;entry=entry->next) {
            if(!step(arm->location))return false;
            const auto* f=function(entry);
            if(!f||!f->constructor||!f->is_explicit||f->type->param_count!=1)continue;
            const auto* arg=f->type->params[0];
            if(arg->kind!=TypeKind::Pointer)continue;
            if(found||f->owner!=c->scope||entry->access!=Access::Public||entry->introduced_by_using||
               !binding_identity(entry)||f->defined||f->deleted||f->default_arguments||
               !checked_type(arg)||arg->cv||!checked_type(arg->element)||arg->element->cv!=kConst||
               arg->element->kind!=TypeKind::Fundamental||arg->element->fundamental!=FundamentalType::Char)return false;
            found=true;
        }
        return found;
    }
    ExtentRecord::Operation extent_operation(const ExtentRecord& r,const ExtentMethod& m,const FunctionBody& d) {
        using R=ExtentRecord;
        const auto& body=d.body->items;
        if(body.size==1&&!m.argument&&!m.f->is_operator&&m.f->nothrow&&d.body->function_body_syntax==kOrdinaryReturn) {
            const auto* e=inert_return(body[0]);
            if(m.result==R::Size&&m.cv&&iterator_id(e,r.extent->name))return R::Query;
            if(m.result==R::Empty&&m.cv&&extent_test(e,r.extent->name,TokenKind::OP_EQ,"0"))return R::Query;
            if(m.result==(m.cv?R::ConstReference:R::Reference)&&extent_boundary(r,m,e))return R::Boundary;
            return extent_pointer(r,m,body[0]);
        }
        if(m.result==R::Void&&body.size==1&&m.argument&&!m.cv&&!m.f->nothrow&&!m.f->is_operator&&
           !d.body->function_body_syntax&&extent_fill(r,m,body[0]))return R::Fill;
        if(body.size==2&&m.argument&&m.result==(m.cv?R::ConstReference:R::Reference)&&
           d.body->function_body_syntax==kOrdinaryReturn) {
            const auto* test=inert_branch(body[0]);
            const auto* guard=test?iterator_binary(test->condition.expression,TokenKind::OP_GE):nullptr;
            if(!guard||!iterator_id(guard->left,m.argument)||!iterator_id(guard->right,r.extent->name)||
               !extent_element(r,m,inert_return(body[1]),m.argument))return R::None;
            if(m.f->is_operator&&m.f->nothrow&&test->then_branch->kind==StmtKind::Expression&&
               !static_cast<const ExpressionStmt*>(test->then_branch)->contract_assertion&&
               iterator_trap(test->then_branch,m.f->scope->children,r.cls->templ->definition_ordinal))return R::Index;
            if(!m.f->is_operator&&!m.f->nothrow&&extent_failure(r,m,test->then_branch))return R::Checked;
        }
        return R::None;
    }
    bool extent_methods(ExtentRecord& r,const ClassSpecifier& w,unsigned start) {
        std::unordered_set<const FunctionEntity*> methods;
        for(unsigned i=start;i<w.members.size;++i) {
            const auto* piece=w.members[i];
            if(!piece||piece->kind!=DeclKind::Function||!step(piece->location))return false;
            const auto& decl=static_cast<const FunctionDecl&>(*piece);
            ExtentMethod method{function(decl.declared),ExtentRecord::Value,nullptr,false};
            if(!extent_signature(r,decl,method))return false;
            auto role=extent_operation(r,method,decl.body);
            if(role==ExtentRecord::None||!methods.insert(method.f).second||!r.methods.emplace(method.f,role).second)
                return false;
        }
        for(const auto* method:methods)if(!service_overloads(method,methods,w.location))return false;
        return true;
    }

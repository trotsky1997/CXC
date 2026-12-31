// SPDX-License-Identifier: Apache-2.0
// Formation only. These byte searches assume a valid NUL-terminated input
// at execution; proving a cursor's syntactic origin and its stop conditions
// does not prove that precondition. Demand and lowering must both be absent
// outside this closed, typed family. Never enter it in definitions_.
    enum class SearchType { None, Read, Mutable, Char, Int, Byte, ByteLocal, Bool, Null, Count, Table, PlainChar };
    enum class SearchKind { First, Last, Any, Sequence };
    struct SearchFamily {
        const Scope* owner=nullptr;
        const Binding* readers[4]{};
        const Binding* wrappers[4]{};
    } searches_;

    bool search_type(const Type* t,SearchType role) {
        if(!checked_type(t)||t->dependence==2||t->target!=target_model::Target::Linux)return false;
        if(role==SearchType::Table)
            return t->kind==TypeKind::Pointer&&!t->cv&&search_type(t->element,SearchType::Mutable);
        if(role==SearchType::Count)return wide_unsigned(t)&&!t->cv;
        if(role==SearchType::Read||role==SearchType::Mutable)
            return t->kind==TypeKind::Pointer&&!t->cv&&checked_type(t->element)&&
                t->element->kind==TypeKind::Fundamental&&t->element->fundamental==FundamentalType::Char&&
                t->element->cv==(role==SearchType::Read?kConst:0)&&t->element->target==t->target;
        if(t->kind!=TypeKind::Fundamental||t->cv!=((role==SearchType::Char||role==SearchType::ByteLocal)?kConst:0))
            return false;
        const auto k=t->fundamental;
        switch(role) {
        case SearchType::Char:case SearchType::PlainChar:return k==FundamentalType::Char;
        case SearchType::Int:return k==FundamentalType::Int;
        case SearchType::Byte:case SearchType::ByteLocal:return k==FundamentalType::UnsignedChar;
        case SearchType::Bool:return k==FundamentalType::Bool;
        case SearchType::Null:return k==FundamentalType::NullptrT;
        default:return false;
        }
    }
    // Exact primitive standard conversions. Reject replacement calls, user
    // conversions, reference binding, hidden temporaries and cv changes
    // except for the initial qualification of the wrapper's first argument.
    bool search_value(const Expr* e,ExprKind kind,SearchType from,ValueCategory category,
                      SearchType to,bool init=false,const Entity* entity=nullptr,bool zero=false) {
        using T=SearchType;
        if(!e||e->kind!=kind||!step(e->location))return false;
        const auto* x=e->facts;
        if(!x||x->category!=category||x->entity!=entity||!search_type(x->type,from)||
           x->flags!=(kind==ExprKind::Call?kDirectCall:zero?kNullLiteral:0))return false;
        const auto* c=x->conversion;
        if(to==T::None)return !c;
        const bool qualification=from==T::Mutable&&to==T::Read;
        const auto second=from==T::Null?ValueConversion::NullPointer:
            (from==T::Read||from==T::Mutable||from==T::Table)&&to==T::Bool?ValueConversion::PointerBoolean:
            from==T::Char&&to==T::Bool?ValueConversion::Boolean:
            to==T::Byte||(from==T::Int&&to==T::Count)?ValueConversion::IntegralConversion:
            to==T::Int&&from!=T::Int?ValueConversion::IntegralPromotion:ValueConversion::None;
        return c&&c->form==ConversionForm::Standard&&!c->constructor&&!c->argument&&!c->after&&
            !c->implicit_object&&!c->initializer_list&&!c->array_list&&!c->ambiguous&&
            c->c_array_extension==CArrayPointerExtension::None&&
            !c->temporary&&!c->function_lvalue&&!c->rvalue_reference&&c->initialization==init&&
            c->qualification==qualification&&c->second==second&&search_type(c->target,to)&&
            c->first==(category==ValueCategory::PRValue?LvalueTransform::None:LvalueTransform::LvalueToRvalue);
    }
    bool search_id(const Expr* e,const Entity* source,SearchType from,SearchType to,
                   bool init=false,bool returned=false) {
        return source&&search_value(e,ExprKind::Id,from,returned?ValueCategory::XValue:ValueCategory::LValue,
                                    to,init,source)&&same_type(e->facts->type,source->type)&&
            expected_param_name(static_cast<const IdExpr*>(e)->name,source->name);
    }
    bool search_null(const Expr* e) {
        return search_value(e,ExprKind::KeywordLiteral,SearchType::Null,ValueCategory::PRValue,SearchType::Read,true)&&
            static_cast<const KeywordLiteralExpr*>(e)->keyword==TokenKind::KW_NULLPTR;
    }
    static bool search_word(const DeclSpecifier& spec,TokenKind token) {
        return spec.kind==DeclSpecKind::Keyword&&spec.keyword==token;
    }
    static bool search_specifiers(const Slice<DeclSpecifier>& spec,SearchType role,bool fn=false) {
        const bool constant=role==SearchType::Read||role==SearchType::ByteLocal;
        const bool byte=role==SearchType::Byte||role==SearchType::ByteLocal;
        if(spec.size!=1u+constant+byte+fn)return false;
        unsigned i=0;
        if(fn&&!search_word(spec[i++],TokenKind::KW_INLINE))return false;
        if(constant&&!search_word(spec[i++],TokenKind::KW_CONST))return false;
        if(byte&&!search_word(spec[i++],TokenKind::KW_UNSIGNED))return false;
        return search_word(spec[i],role==SearchType::Int?TokenKind::KW_INT:TokenKind::KW_CHAR);
    }
    static bool search_scalar_declarator(const Declarator* d) {
        return d&&!d->abstract&&!d->nested&&!d->attributes&&d->pack==PackPosition::None&&
            !d->c_prototype_star&&!d->c_nested_type_attributes&&d->pointers.empty()&&d->suffixes.empty()&&
            plain_name(d->name)&&!d->name->qualified();
    }
    const Expr* search_cast(const Expr* e,SearchType role,SearchType to,bool init=true) {
        if(!search_value(e,ExprKind::Cast,role,ValueCategory::PRValue,to,init))return nullptr;
        const auto& cast=static_cast<const CastExpr&>(*e);
        if(!cast.type||!search_specifiers(cast.type->specifiers,role)||
           cast.cast!=(role==SearchType::Mutable?TokenKind::KW_CONST_CAST:TokenKind::KW_STATIC_CAST))return nullptr;
        const auto* d=cast.type->declarator;
        if(role==SearchType::Byte?d!=nullptr:!cast_reference_declarator(d,TokenKind::OP_STAR,true,false))return nullptr;
        return cast.operand;
    }

    static const Expr* search_expr(const Stmt* s) {
        return s&&s->kind==StmtKind::Expression&&!static_cast<const ExpressionStmt*>(s)->contract_assertion?
            static_cast<const ExpressionStmt*>(s)->expression:nullptr;
    }
    static const CompoundStmt* search_block(const Stmt* s,unsigned count) {
        return s&&s->kind==StmtKind::Compound&&!s->selection_init&&
            static_cast<const CompoundStmt*>(s)->items.size==count?static_cast<const CompoundStmt*>(s):nullptr;
    }
    static const IfStmt* search_if(const Stmt* s) {
        if(!s||s->kind!=StmtKind::If)return nullptr;
        const auto* i=static_cast<const IfStmt*>(s);
        return !i->is_constexpr&&!i->constexpr_value&&i->consteval_kind==IfStmt::Consteval::None&&
            !i->condition.declaration&&!i->else_branch?i:nullptr;
    }
    bool search_advance(const Expr* e,const Entity* cursor,bool postfix=false) {
        using T=SearchType;
        if(!search_value(e,postfix?ExprKind::Postfix:ExprKind::Unary,T::Read,
                         postfix?ValueCategory::PRValue:ValueCategory::LValue,postfix?T::Read:T::None))return false;
        const auto& step=static_cast<const UnaryExpr&>(*e);
        return step.op==TokenKind::OP_INC&&search_id(step.operand,cursor,T::Read,T::None);
    }
    bool search_read(const Expr* e,const Entity* origin,SearchType to,bool init=false,bool postfix=false) {
        using T=SearchType;
        if(!search_value(e,ExprKind::Unary,T::Char,ValueCategory::LValue,to,init))return false;
        const auto& load=static_cast<const UnaryExpr&>(*e);
        return load.op==TokenKind::OP_STAR&&(postfix?search_advance(load.operand,origin,true):
            search_id(load.operand,origin,T::Read,T::Read));
    }
    bool search_stop(const Stmt* s,const Entity* cursor,const Entity* result) {
        using T=SearchType;
        const auto* i=search_if(s);
        if(!i||!search_value(i->condition.expression,ExprKind::Unary,T::Bool,ValueCategory::PRValue,T::Bool))return false;
        const auto& guard=static_cast<const UnaryExpr&>(*i->condition.expression);
        const auto* r=inert_return(i->then_branch);
        return guard.op==TokenKind::OP_LNOT&&search_read(guard.operand,cursor,T::Bool)&&
            (result?search_id(r,result,T::Read,T::Read,true,true):search_null(r));
    }
    const BinaryExpr* search_compare(const Expr* e,TokenKind token) {
        return search_value(e,ExprKind::Binary,SearchType::Bool,ValueCategory::PRValue,SearchType::Bool)&&
            static_cast<const BinaryExpr*>(e)->op==token?static_cast<const BinaryExpr*>(e):nullptr;
    }
    // The only objects formed in a search are automatic scalars. Require
    // a fresh local with its own binding and just the prescribed origin.
    const Entity* search_local(const FunctionEntity* f,const Stmt* s,SearchType role,const Entity* origin) {
        using T=SearchType;
        if(!s||s->kind!=StmtKind::Declaration)return nullptr;
        const auto* decl=static_cast<const DeclarationStmt*>(s)->declaration;
        if(!decl||decl->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        if(d.attributes||d.decomposition||d.declarators.size!=1||!search_specifiers(d.specifiers,role))return nullptr;
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* init=x.initializer;
        if(!b||!b->declared_in||b->declared_in->kind!=ScopeKind::Block||
           !enclosing_scope(f->scope,b->declared_in)||!binding_identity(b)||b->kind!=BindingKind::Variable||
           b->entity->kind!=EntityKind::Variable||b->entity->owner!=b->declared_in||!automatic(b->entity)||
           !b->name||b->entity->name!=b->name||!search_type(b->type,role)||!init||
           init->kind!=InitializerKind::Assign||init->array_copy||!init->arguments.empty())return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* lookup=graph_.names.find(b->declared_in,b->name);
        const auto* q=x.declarator;
        if(!lookup||lookup->value!=b||!v->defined||v->is_constexpr||v->is_inline||v->is_mutable||v->constructor||
           (role==T::Read?!cast_reference_declarator(q,TokenKind::OP_STAR,false,false):!search_scalar_declarator(q))||
           !expected_param_name(q->name,b->name))return nullptr;
        const auto* e=init->expression;
        if(role==T::ByteLocal) {
            if(!search_id(search_cast(e,T::Byte,T::ByteLocal),origin,T::Int,T::Byte))return nullptr;
        }else if(origin?!search_id(e,origin,T::Read,T::Read,true):!search_null(e))return nullptr;
        return v;
    }
    // Both character searches compare the byte before the stop test,
    // including the terminator. The post-incremented value in Last is
    // read only at the old cursor; the updated pointer is not returned.
    bool search_character(const FunctionEntity* f,const Entity* text,const Entity* key,bool last) {
        using T=SearchType;
        const auto& body=f->body->body->items;
        if(body.size!=(last?4u:2u))return false;
        const auto* byte=search_local(f,body[0],T::ByteLocal,key);
        const auto* loop=body[last?2:1];
        if(!byte||!loop||loop->kind!=(last?StmtKind::Do:StmtKind::For))return false;
        const auto* block=last?search_block(static_cast<const DoStmt*>(loop)->body,1):
                               search_block(static_cast<const ForStmt*>(loop)->body,3);
        const auto* match=block?search_if(block->items[0]):nullptr;
        const auto* eq=match?search_compare(match->condition.expression,TokenKind::OP_EQ):nullptr;
        if(!eq||!search_read(search_cast(eq->left,T::Byte,T::Int,false),text,T::Byte)||
           !search_id(eq->right,byte,T::ByteLocal,T::Int))return false;
        if(!last) {
            const auto& scan=static_cast<const ForStmt&>(*loop);
            return !scan.init_expression&&!scan.init_declaration&&!scan.condition&&!scan.iteration&&
                search_id(inert_return(match->then_branch),text,T::Read,T::Read,true,true)&&
                search_stop(block->items[1],text,nullptr)&&search_advance(search_expr(block->items[2]),text);
        }
        const auto* saved=search_local(f,body[1],T::Read,nullptr);
        const auto* write=search_expr(match->then_branch);
        if(!saved||saved->owner!=byte->owner||!search_value(write,ExprKind::Assign,T::Read,ValueCategory::LValue,T::None))
            return false;
        const auto& assignment=static_cast<const BinaryExpr&>(*write);
        return assignment.op==TokenKind::OP_ASS&&search_id(assignment.left,saved,T::Read,T::None)&&
            search_id(assignment.right,text,T::Read,T::Read,true)&&
            search_read(static_cast<const DoStmt*>(loop)->condition,text,T::Bool,false,true)&&
            search_id(inert_return(body[3]),saved,T::Read,T::Read,true,true);
    }
    // Resolve the exact direct call through the real named namespace,
    // checked overload pair and original argument bindings. A mutable
    // result may only come back through its own read-only partner.
    bool search_call(const FunctionEntity* f,const Expr* e,const Entity* text,const Entity* key,
                     const FunctionEntity* callee,bool wrapper) {
        using T=SearchType;
        if(!callee||!search_value(e,ExprKind::Call,T::Read,ValueCategory::PRValue,wrapper?T::Mutable:T::Bool,false,callee))
            return false;
        // Only the wrapper supplies a const_cast destination. The
        // selected call itself must still have the read-only result.
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* id=call.callee;
        if(call.arguments.size!=2||!same_type(e->facts->type,callee->type->canonical->element)||
           !id||id->kind!=ExprKind::Id||!id->facts||id->facts->entity!=callee||id->facts->flags||
           id->facts->category!=ValueCategory::LValue||id->facts->conversion||!same_type(id->facts->type,callee->type))
            return false;
        const auto* n=static_cast<const IdExpr*>(id)->name;
        if(!plain_name(n)||!element_namespace(f->scope,n,f->owner,1,1,f->definition_ordinal)||f->owner!=callee->owner||
           n->last().identifier!=callee->name)return false;
        if(!wrapper)return search_id(call.arguments[0],key,T::Read,T::Read,true)&&
            search_read(call.arguments[1],text,T::Int,true);
        const auto second=search_type(key->type,T::Int)?T::Int:T::Read;
        return f->name==callee->name&&same_type(key->type,callee->type->canonical->params[1])&&
            search_id(search_cast(call.arguments[0],T::Read,T::Read),text,T::Mutable,T::Read)&&
            search_id(call.arguments[1],key,second,second,true);
    }
    bool search_string(const FunctionEntity* f,const Entity* text,const Entity* key,bool sequence) {
        using T=SearchType;
        const auto& body=f->body->body->items;
        if(body.size!=(sequence?3u:2u)||(sequence&&!search_stop(body[0],key,text))||
           !search_null(inert_return(body[body.size-1])))return false;
        const auto* s=body[sequence?1:0];
        if(!s||s->kind!=StmtKind::For)return false;
        const auto& loop=static_cast<const ForStmt&>(*s);
        if(loop.init_expression||loop.init_declaration||!loop.condition||loop.condition->declaration||
           !search_read(loop.condition->expression,text,T::Bool)||!search_advance(loop.iteration,text))return false;
        if(!sequence) {
            const auto* i=search_if(loop.body);
            const auto* first=searches_.readers[static_cast<unsigned>(SearchKind::First)];
            return i&&search_call(f,i->condition.expression,text,key,function(first),false)&&
                search_id(inert_return(i->then_branch),text,T::Read,T::Read,true,true);
        }
        // The inner cursors must be distinct automatic copies, in order,
        // of the current text position and pattern base. The short-circuit
        // operand tests the pattern byte before comparing; a nonzero equal
        // pair is the only way to advance either cursor.
        const auto* block=search_block(loop.body,4);
        if(!block)return false;
        const auto* cursor=search_local(f,block->items[0],T::Read,text);
        const auto* part=search_local(f,block->items[1],T::Read,key);
        const auto* scan=block->items[2];
        if(!cursor||!part||cursor==part||cursor->owner!=part->owner||!scan||scan->kind!=StmtKind::While)return false;
        const auto& w=static_cast<const ConditionalLoopStmt&>(*scan);
        const auto* both=search_compare(w.condition.expression,TokenKind::OP_LAND);
        const auto* equal=both?search_compare(both->right,TokenKind::OP_EQ):nullptr;
        const auto* advance=search_block(w.body,2);
        return !w.condition.declaration&&equal&&advance&&search_read(both->left,part,T::Bool)&&
            search_read(equal->left,cursor,T::Int)&&search_read(equal->right,part,T::Int)&&
            search_advance(search_expr(advance->items[0]),cursor)&&search_advance(search_expr(advance->items[1]),part)&&
            search_stop(block->items[3],part,text);
    }
    bool dormant_search(const FunctionDecl& d,const FunctionEntity* f,const Scope* scope) {
        using T=SearchType;
        if(!f||!f->is_inline||f->member||f->c_linkage||f->internal_linkage||f->inline_member||f->is_constexpr||
           f->is_operator||f->is_static||f->used||f->definition_demanded||f->demands||f->last_demand||
           f->primary||f->contracts||f->constraint_predicate||f->default_arguments||f->defaulted||
           f->denotes||f->always_inline||f->gnu_inline||f->naked||f->noreturn||f->unavailable||f->overloadable||
           f->definition_location!=d.location+1||!scope||scope!=f->owner||scope->parent!=graph_.global||
           scope->kind!=ScopeKind::Namespace||!scope->entity||!scope->entity->name||!isolated_at(scope,f->definition_ordinal)||
           (searches_.owner&&searches_.owner!=scope)||summaries_||analyzer_.c_source()||unexpected_enrolled_||
           expected_provider_witness_||allocation_role_||!byte_definition(d,f))return false;
        const auto* sig=f->type->canonical;
        const auto* decl=d.declarator;
        const auto* b=d.declared;
        if(sig->param_count!=2||!sig->params||!same_type(sig->element,sig->params[0])||
           !cast_reference_declarator(decl,TokenKind::OP_STAR,false,true)||
           !expected_param_name(decl->name,b->name)||f->name!=b->name||b->declared_in!=scope||
           b->kind!=BindingKind::Function||b->introduced_by_using||b->hidden||b->invisible||
           f->scope->parent!=scope)return false;
        const auto& suffix=decl->suffixes[0];
        const bool wrap=search_type(sig->element,T::Mutable);
        const bool character=search_type(sig->params[1],T::Int);
        if((!wrap&&!search_type(sig->element,T::Read))||(!character&&!search_type(sig->params[1],T::Read))||
           !search_specifiers(d.specifiers,wrap?T::Mutable:T::Read,true)||
           suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||
           suffix.qualifiers.size!=1||suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||
           suffix.qualifiers[0].has_operand||suffix.qualifiers[0].noexcept_operand||
           f->parameters->ellipsis||f->parameters->has_defaults)return false;
        const Entity* inputs[2]{};
        auto* param=f->scope->bindings;
        for(unsigned i=0;i<2;++i) {
            const auto* arg=f->parameters->parameters[i];
            const auto* q=arg->declarator;
            const auto role=i?(character?T::Int:T::Read):(wrap?T::Mutable:T::Read);
            if(!search_specifiers(arg->specifiers,role)||
               (role==T::Int?!search_scalar_declarator(q):!cast_reference_declarator(q,TokenKind::OP_STAR,false,false))||
               !exchange_parameter(f->scope,param,q->name->last().identifier,sig->params[i])||
               param->dependent||!binding_identity(param))return false;
            inputs[i]=param->entity;
            param=param->next;
        }
        if(param||inputs[0]==inputs[1])return false;
        const auto& body=d.body.body->items;
        if(wrap) {
            if(body.size!=1)return false;
            const auto* call=search_cast(inert_return(body[0]),T::Mutable,T::Mutable);
            unsigned i=0;
            while(i<4&&(!searches_.readers[i]||searches_.readers[i]->name!=f->name))++i;
            if(i==4||searches_.wrappers[i]||!search_call(f,call,inputs[0],inputs[1],function(searches_.readers[i]),true))
                return false;
            searches_.wrappers[i]=b;
            ++out_.dormant_search_edges;
        }else {
            const auto role=character?(body.size==4?SearchKind::Last:SearchKind::First):
                                      (body.size==3?SearchKind::Sequence:SearchKind::Any);
            auto& slot=searches_.readers[static_cast<unsigned>(role)];
            if(slot||(character?!search_character(f,inputs[0],inputs[1],role==SearchKind::Last):
                                !search_string(f,inputs[0],inputs[1],role==SearchKind::Sequence)))return false;
            slot=b;
            if(role==SearchKind::Any)++out_.dormant_search_edges;
        }
        searches_.owner=scope;
        out_.dormant_searches.push_back(f);
        return true;
    }
    bool audit_dormant_searches() {
        if(!searches_.owner)return true;
        const auto fail=[&](const char* reason){unknown(UINT32_MAX,reason);return false;};
        if(out_.dormant_searches.size()!=8||out_.dormant_search_edges!=5)
            return fail("incomplete dormant byte-search overload family");
        // Non-member inline functions use the root epoch. Its nodes collapse
        // repeated calls and OR together address-only and call demands. Match
        // *both* the original observations and actual nodes against the five
        // checked expressions. Only First has a second edge (from Any).
        const DemandList* expected[4]{};
        for(unsigned i=0;i<4;++i) {
            const auto* reader=searches_.readers[i];
            const auto* wrapper=searches_.wrappers[i];
            const auto* r=function(reader);
            const auto* w=function(wrapper);
            if(!r||!w||reader->name!=wrapper->name||definitions_.contains(r)||definitions_.contains(w))
                return fail("dormant byte-search identity is incomplete or executable");
            const auto* lookup=graph_.names.find(searches_.owner,reader->name);
            const auto* list=lookup?lookup->functions:nullptr;
            if(!list||!list->next||list->next->next||lookup->type||lookup->tag||
               !((list->binding==reader&&list->next->binding==wrapper)||
                 (list->binding==wrapper&&list->next->binding==reader)))
                return fail("dormant byte-search overload set differs from its checked pair");
            const unsigned calls=i==static_cast<unsigned>(SearchKind::First)?2:1;
            if(w->demand_node||w->odr_use_observations||r->odr_use_observations==UINT8_MAX||
               r->odr_use_observations!=calls||!r->demand_node||r->demand_node->function!=r||!r->demand_node->call)
                return fail("external demand on a dormant byte-search operation lacks a runtime extent proof");
            expected[i]=r->demand_node;
        }
        for(const auto* node=graph_.root_demands;node;node=node->next) {
            if(!step(UINT32_MAX))return false;
            for(auto& entry:expected)if(node==entry){entry=nullptr;break;}
        }
        for(const auto* entry:expected)if(entry)return fail("missing internal byte-search root demand");
        return true;
    }

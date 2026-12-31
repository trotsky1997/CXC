// SPDX-License-Identifier: Apache-2.0
// Closed, dormant text queries. The tables have static storage duration;
// only constant, NUL-terminated literal pointers may be returned. The two
// non-defining C callees are opaque, even after checking their ABI. Their
// results and the input span are never trusted to execute these bodies.
    enum class QueryAtom { None, Enum, Int, Uint, Size, Bool, Read, Bytes, Row, Rows, Array, String };
    struct Query {
        const FunctionEntity* f=nullptr;
        const EnumEntity* key=nullptr;
        const Entity* arg=nullptr;
        const Entity* size=nullptr;
        const VariableEntity* table=nullptr;
        const VariableEntity* index=nullptr;
        const Scope* services=nullptr;
        const FunctionEntity* compare=nullptr;
        const FunctionEntity* measure=nullptr;
        const Expr* sites[4]={};
        unsigned literals=0,calls=0;
    };
    Query query_switch_,query_index_,query_match_;
    bool query_type(const Query& q,const Type* t,QueryAtom a) {
        using A=QueryAtom;
        if(!checked_type(t)||t->dependence==2||t->target!=target_model::Target::Linux||
           t->cv!=(a==A::Row?kConst:0))return false;
        switch(a) {
        case A::Enum:return enum_type(t)&&t->entity==q.key;
        case A::Int:return int32(t);
        case A::Uint:return uint32(t);
        case A::Size:return wide_unsigned(t);
        case A::Bool:return pair_bool(t);
        case A::Read:return search_type(t,SearchType::Read);
        case A::Bytes:return service_void_pointer(t,kConst)&&checked_type(t->element);
        case A::Row:return t->kind==TypeKind::Pointer&&search_type(t->unqualified,SearchType::Read)&&
            same_type(t->element,t->unqualified->element);
        case A::Rows:return t->kind==TypeKind::Pointer&&query_type(q,t->element,A::Row);
        case A::Array:case A::String:
            return t->kind==TypeKind::Array&&!t->runtime_array()&&!t->c_variably_modified&&
                t->bound>=1&&t->bound<=256&&(a==A::Array?query_type(q,t->element,A::Row):
                                                         search_type(t->element,SearchType::Char));
        default:return false;
        }
    }
    bool query_node(const Query& q,const Expr* e,ExprKind kind,QueryAtom from,QueryAtom to,
                    bool init=false,const Entity* entity=nullptr) {
        using A=QueryAtom;
        if(!e||e->kind!=kind||!step(e->location))return false;
        const auto* x=e->facts;
        const bool label=entity&&entity->kind==EntityKind::Enumerator;
        const bool lvalue=(kind==ExprKind::Id&&!label)||kind==ExprKind::Subscript||kind==ExprKind::BracedInit||
            kind==ExprKind::Unary||kind==ExprKind::Assign||from==A::String;
        if(!x||x->entity!=entity||!query_type(q,x->type,from)||
           x->category!=(lvalue?ValueCategory::LValue:ValueCategory::PRValue))return false;
        const unsigned flags=kind==ExprKind::Call?kDirectCall:label?kFolded:
            kind==ExprKind::Literal&&from==A::Int&&x->value==0?kNullLiteral:0;
        if(x->flags!=flags)return false;
        const auto* c=x->conversion;
        if(to==A::None)return !c;
        // An explicit enum cast records its own conversion, with no
        // separate implicit value transformation on the operand.
        const auto first=from==A::Enum&&to==A::Uint?LvalueTransform::None:
            from==A::String||from==A::Array?LvalueTransform::ArrayToPointer:
            lvalue?LvalueTransform::LvalueToRvalue:LvalueTransform::None;
        const auto second=to==A::Bytes?ValueConversion::PointerToVoid:
            from==A::Size&&to==A::Bool?ValueConversion::Boolean:
            (from==A::Int&&(to==A::Uint||to==A::Size))||(from==A::Uint&&to==A::Size)?
                ValueConversion::IntegralConversion:ValueConversion::None;
        return pair_standard(c)&&!c->argument&&!c->constructor&&!c->rvalue_reference&&c->initialization==init&&
            c->first==first&&c->second==second&&query_type(q,c->target,to)&&
            query_type(q,c->result,to==A::Row?A::Read:to);
    }
    bool query_name(const Query& q,const Expr* e,const Entity* x,QueryAtom in,QueryAtom out,bool init=false) {
        return x&&query_node(q,e,ExprKind::Id,in,out,init,x)&&same_type(x->type,e->facts->type)&&
            expected_param_name(static_cast<const IdExpr*>(e)->name,x->name);
    }
    bool query_number(const Query& q,const Expr* e,unsigned n,QueryAtom to,bool init=false) {
        if(!query_node(q,e,ExprKind::Literal,QueryAtom::Int,to,init)||e->facts->value!=n)return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        return !l.floating&&!l.imaginary&&!l.bit_int&&!l.has_string_value;
    }
    const BinaryExpr* query_binary(const Query& q,const Expr* e,TokenKind op,
                                   QueryAtom from=QueryAtom::Bool,QueryAtom to=QueryAtom::Bool,bool init=false) {
        return query_node(q,e,ExprKind::Binary,from,to,init)&&static_cast<const BinaryExpr*>(e)->op==op?
            static_cast<const BinaryExpr*>(e):nullptr;
    }
    // Bounded inspection of decoded bytes, never the source spelling.
    bool query_literal(Query& q,const Expr* e,QueryAtom to,bool empty=false,std::string* decoded=nullptr) {
        if(!query_node(q,e,ExprKind::Literal,QueryAtom::String,to,true))return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        if(l.bit_int||l.floating||l.imaginary||l.spelling.length>4096)return false;
        std::vector<uint64_t> scratch;
        StringLiteralFacts meta{};
        const auto bytes=ReadStringCodeUnits(l,scratch,&meta);
        if(!bytes||meta.suffix_length||meta.element!=FundamentalType::Char||meta.units!=bytes.size()||
           bytes.size()!=e->facts->type->bound||(bytes.size()==1)!=empty||bytes[bytes.size()-1])return false;
        for(unsigned i=0;i+1<bytes.size();++i) {
            if(!step(e->location)||!bytes[i]||bytes[i]>255)return false;
            if(decoded)decoded->push_back(static_cast<char>(bytes[i]));
        }
        ++q.literals;
        return true;
    }
    bool query_label(const Query& q,const Expr* e,bool returned,uint64_t ordinal) {
        const auto* v=named(e);
        if(!enumerator_value(e)||!query_node(q,e,ExprKind::Id,QueryAtom::Enum,QueryAtom::Enum,returned,v)||
           e->facts->value!=ordinal||v->owner!=q.key->scope)return false;
        const auto* n=static_cast<const IdExpr*>(e)->name;
        return plain_name(n)&&!n->typename_keyword&&!n->global&&n->components.size==2&&
            n->components[0].identifier==q.key->name&&n->last().identifier==v->name;
    }
    bool query_switch(Query& q) {
        const auto& items=q.f->body->body->items;
        if(items.size!=2||!items[0]||items[0]->kind!=StmtKind::Switch||
           !query_literal(q,inert_return(items[1]),QueryAtom::Read,true))return false;
        const auto& sw=static_cast<const ConditionalLoopStmt&>(*items[0]);
        const auto* block=search_block(sw.body,q.key->definition->enumerators.size);
        if(!block||sw.condition.declaration||
           !query_name(q,sw.condition.expression,q.arg,QueryAtom::Enum,QueryAtom::Enum))return false;
        // The checked byte enum has exactly N different values 0..N-1.
        uint64_t covered=0;
        for(const auto* s:block->items) {
            if(!s||s->kind!=StmtKind::Case)return false;
            const auto& c=static_cast<const CaseStmt&>(*s);
            if(c.range_end||c.converted_high||c.converted>=block->items.size||
               !query_label(q,c.value,false,c.converted)||!query_literal(q,inert_return(c.body),QueryAtom::Read))
                return false;
            const uint64_t bit=uint64_t(1)<<c.converted;
            if(covered&bit)return false;
            covered|=bit;
        }
        return true;
    }

    // Only a single simple definition in this very function. The two
    // static arrays and the loop induction variable cannot alias each other.
    const InitDeclarator* query_local(const Query& q,const Decl* decl,bool table) {
        if(!decl||decl->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        if(d.attributes||d.decomposition||d.declarators.size!=1)return nullptr;
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* a=x.declarator;
        const auto* init=x.initializer;
        if(!b||!b->name||!b->declared_in||b->declared_in->kind!=ScopeKind::Block||
           !enclosing_scope(q.f->scope,b->declared_in)||!binding_identity(b)||b->kind!=BindingKind::Variable||
           b->entity->kind!=EntityKind::Variable||b->entity->owner!=b->declared_in||b->entity->name!=b->name||
           !a||!expected_param_name(a->name,b->name)||a->pack!=PackPosition::None||a->attributes||a->abstract||
           a->nested||a->c_prototype_star||a->c_nested_type_attributes||!init||init->kind!=InitializerKind::Assign||
           init->array_copy||!init->arguments.empty()||init->array_element||init->parenthesized_aggregate)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* lookup=graph_.names.find(b->declared_in,b->name);
        if(!lookup||lookup->value!=b||!v->defined||v->is_static!=table||v->is_extern||v->is_thread_local||
           v->member||v->structured_binding||v->is_constexpr||v->is_inline||v->is_mutable||v->constructor||
           v->templ||v->alignment_request||v->c_scope_cleanup||v->uninitialized||v->init_capture||
           !query_type(q,v->type,table?QueryAtom::Array:QueryAtom::Uint))return nullptr;
        const auto& spec=d.specifiers;
        if(!table)return spec.size==1&&search_word(spec[0],TokenKind::KW_UNSIGNED)&&search_scalar_declarator(a)?&x:nullptr;
        if(spec.size!=3||!search_word(spec[0],TokenKind::KW_STATIC)||!search_word(spec[1],TokenKind::KW_CONST)||
           !search_word(spec[2],TokenKind::KW_CHAR)||a->suffixes.size!=1||a->pointers.size!=1)return nullptr;
        const auto& suffix=a->suffixes[0];
        const auto& ptr=a->pointers[0];
        return suffix.kind==DeclaratorSuffixKind::Array&&!suffix.bound&&!suffix.array_static&&!suffix.array_cv&&
            !suffix.array_star&&ptr.kind==TokenKind::OP_STAR&&!ptr.class_name&&!ptr.alternative&&!ptr.atomic&&
            ptr.cv.size==1&&ptr.cv[0]==TokenKind::KW_CONST?&x:nullptr;
    }
    bool query_table(Query& q,const Stmt* s,unsigned count) {
        if(!count||!s||s->kind!=StmtKind::Declaration)return false;
        const auto* x=query_local(q,static_cast<const DeclarationStmt*>(s)->declaration,true);
        if(!x)return false;
        q.table=static_cast<const VariableEntity*>(x->declared->entity);
        const auto* e=x->initializer->expression;
        uint64_t size=0,align=0;
        if(q.table->type->bound!=count||!analyzer_.object_layout(q.table->type,size,align)||size!=count*8||align!=8||
           !query_node(q,e,ExprKind::BracedInit,QueryAtom::Array,QueryAtom::None)||!same_type(q.table->type,e->facts->type))
            return false;
        const auto& init=static_cast<const BracedInitList&>(*e);
        if(init.elements.size!=count||init.designators||init.has_c_designators||!init.c_designators.empty()||
           init.union_member||init.result_source)return false;
        for(const auto* item:init.elements)if(!query_literal(q,item,QueryAtom::Row))return false;
        return true;
    }
    const Expr* query_element(const Query& q,const Expr* e,QueryAtom to) {
        using A=QueryAtom;
        if(!query_node(q,e,ExprKind::Subscript,A::Row,to,to!=A::None)||
           !same_type(q.table->type->element,e->facts->type))return nullptr;
        const auto& x=static_cast<const SubscriptExpr&>(*e);
        return !x.extended_subscript&&x.multi_arguments.empty()&&query_name(q,x.base,q.table,A::Array,A::Rows)&&
            same_type(x.base->facts->conversion->result->element,q.table->type->element)?x.index:nullptr;
    }
    bool query_sizeof(const Query& q,const Expr* e,bool array) {
        if(!query_node(q,e,ExprKind::Sizeof,QueryAtom::Size,QueryAtom::Size))return false;
        const auto& x=static_cast<const SizeofExpr&>(*e);
        if(x.type||!x.parenthesized||e->facts->value!=8*(array?q.table->type->bound:1))return false;
        return array?query_name(q,x.operand,q.table,QueryAtom::Array,QueryAtom::None):
            query_number(q,query_element(q,x.operand,QueryAtom::None),0,QueryAtom::Int);
    }
    bool query_index_cast(const Query& q,const Expr* e,QueryAtom to) {
        if(!query_node(q,e,ExprKind::Cast,QueryAtom::Uint,to))return false;
        const auto& c=static_cast<const CastExpr&>(*e);
        return c.cast==TokenKind::KW_STATIC_CAST&&c.type&&!c.type->declarator&&c.type->specifiers.size==1&&
            search_word(c.type->specifiers[0],TokenKind::KW_UNSIGNED)&&
            query_name(q,c.operand,q.arg,QueryAtom::Enum,QueryAtom::Uint);
    }
    bool query_index(Query& q) {
        using A=QueryAtom;
        const auto& items=q.f->body->body->items;
        if(items.size!=3||!query_table(q,items[0],q.key->definition->enumerators.size))return false;
        // Check the exact table and index on both sides of the guard.
        // A fixed underlying byte can also represent non-enumerator values.
        const auto* guard=search_if(items[1]);
        const auto* ge=guard?query_binary(q,guard->condition.expression,TokenKind::OP_GE):nullptr;
        const auto* bound=ge?query_binary(q,ge->right,TokenKind::OP_DIV,A::Size,A::Size):nullptr;
        return bound&&query_index_cast(q,ge->left,A::Size)&&query_sizeof(q,bound->left,true)&&
            query_sizeof(q,bound->right,false)&&query_literal(q,inert_return(guard->then_branch),A::Read,true)&&
            query_index_cast(q,query_element(q,inert_return(items[2]),A::Read),A::Uint);
    }

    bool query_lookup(const Scope* scope,const FunctionEntity* f,bool imported) {
        const auto* entry=graph_.names.find(scope,f->name);
        const auto* b=entry?entry->value:nullptr;
        return b&&b->kind==BindingKind::Function&&!entry->type&&!entry->tag&&entry->functions&&
            !entry->functions->next&&entry->functions->binding==b&&b->entity==f&&b->name==f->name&&
            b->introduced_by_using==imported&&b->declared_in==scope&&!b->hidden&&!b->invisible&&binding_identity(b);
    }
    const Scope* query_namespace(const Query& q,const Name* n) {
        if(!plain_name(n)||n->components.size!=2)return nullptr;
        const auto* entry=graph_.names.find(graph_.global,n->components[0].identifier);
        const auto* b=entry?entry->type:nullptr;
        if(!b||!b->entity||b->entity->kind!=EntityKind::Namespace)return nullptr;
        const auto* s=static_cast<const NamespaceEntity*>(b->entity)->scope;
        return s&&element_namespace(q.f->scope,n,s,1)?s:nullptr;
    }
    // Four direct calls to two uniquely resolved prototypes. No callee
    // body, callback, default argument, additional use or address escape.
    const CallExpr* query_call(Query& q,const Expr* e,bool compare) {
        using A=QueryAtom;
        if(!e||!e->facts||!e->facts->entity||e->facts->entity->kind!=EntityKind::Function)return nullptr;
        const auto* f=static_cast<const FunctionEntity*>(e->facts->entity);
        const auto result=compare?A::Int:A::Size;
        if(!query_node(q,e,ExprKind::Call,result,result,false,f)||!checked_type(f->type)||
           !f->c_linkage||f->internal_linkage||f->member||!f->nothrow||f->noexcept_pending||f->used||
           f->templated||f->instantiated||f->is_consteval||f->is_constexpr||f->defined||f->deleted||
           f->body||f->default_arguments||f->contracts||f->definition_demanded||f->owner!=graph_.global||
           !explicit_abi_supported(f)||!query_lookup(graph_.global,f,false))return nullptr;
        const auto* sig=f->type->canonical;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* id=call.callee;
        if(!id||id->kind!=ExprKind::Id||!id->facts||id->facts->flags||id->facts->entity!=f||
           id->facts->category!=ValueCategory::LValue||id->facts->conversion||!same_type(id->facts->type,f->type)||
           sig->kind!=TypeKind::Function||sig->function_cv||sig->variadic||sig->param_count!=(compare?3u:1u)||
           !sig->params||sig->param_count!=call.arguments.size||!same_type(sig->element,e->facts->type))return nullptr;
        for(unsigned i=0;i<sig->param_count;++i)
            if(!query_type(q,sig->params[i],compare?(i==2?A::Size:A::Bytes):A::Read))return nullptr;
        const auto* name=static_cast<const IdExpr*>(id)->name;
        auto& service=compare?q.compare:q.measure;
        if(!name||query_namespace(q,name)!=q.services||name->last().identifier!=f->name||
           !query_lookup(q.services,f,true)||(service&&service!=f))return nullptr;
        if(q.calls>=4)return nullptr;
        q.sites[q.calls++]=e;service=f;
        return &call;
    }
    const CallExpr* query_zero(Query& q,const Expr* e) {
        const auto* eq=query_binary(q,e,TokenKind::OP_EQ);
        return eq&&query_number(q,eq->right,0,QueryAtom::Int)?query_call(q,eq->left,true):nullptr;
    }
    bool query_strip(Query& q,const Stmt* s) {
        using A=QueryAtom;
        const auto* i=search_if(s);
        const auto* both=i?query_binary(q,i->condition.expression,TokenKind::OP_LAND):nullptr;
        const auto* first=both?query_binary(q,both->left,TokenKind::OP_LAND):nullptr;
        const auto* enough=first?query_binary(q,first->left,TokenKind::OP_GT):nullptr;
        if(!enough||!query_name(q,enough->left,q.size,A::Size,A::Size))return false;
        const auto* prefix=query_zero(q,first->right);
        const auto* suffix=query_zero(q,both->right);
        if(!prefix||!suffix||!query_name(q,prefix->arguments[0],q.arg,A::Read,A::Bytes,true))return false;
        std::string left,right;
        if(!query_literal(q,prefix->arguments[1],A::Bytes,false,&left)||
           !query_literal(q,suffix->arguments[1],A::Bytes,false,&right)||left!=right)return false;
        const unsigned width=static_cast<unsigned>(left.size());
        // Check the extent guard *before* either call. Both offsets
        // and updates must match the actual equal delimiter widths.
        const auto* start=query_binary(q,suffix->arguments[0],TokenKind::OP_MINUS,A::Read,A::Bytes,true);
        const auto* end=start?query_binary(q,start->left,TokenKind::OP_PLUS,A::Read,A::Read):nullptr;
        if(!end||!query_name(q,end->left,q.arg,A::Read,A::Read)||!query_name(q,end->right,q.size,A::Size,A::Size)||
           !query_number(q,enough->right,2*width,A::Size)||!query_number(q,start->right,width,A::Int)||
           !query_number(q,prefix->arguments[2],width,A::Size,true)||!query_number(q,suffix->arguments[2],width,A::Size,true))
            return false;
        const auto* body=search_block(i->then_branch,2);
        if(!body)return false;
        for(unsigned j=0;j<2;++j) {
            const auto* e=search_expr(body->items[j]);
            const auto a=j?A::Size:A::Read;
            if(!query_node(q,e,ExprKind::Assign,a,A::None))return false;
            const auto& b=static_cast<const BinaryExpr&>(*e);
            if(b.op!=(j?TokenKind::OP_MINUSASS:TokenKind::OP_PLUSASS)||
               !query_name(q,b.left,j?q.size:q.arg,a,A::None)||
               !query_number(q,b.right,j?2*width:width,j?A::Size:A::Int))return false;
        }
        return true;
    }
    bool query_match(Query& q) {
        using A=QueryAtom;
        const auto& items=q.f->body->body->items;
        const unsigned rows=q.key->definition->enumerators.size-1;
        if(items.size!=4||!query_strip(q,items[0])||!query_table(q,items[1],rows)||
           !items[2]||items[2]->kind!=StmtKind::For||!query_label(q,inert_return(items[3]),true,0))return false;
        const auto& loop=static_cast<const ForStmt&>(*items[2]);
        const auto* init=query_local(q,loop.init_declaration,false);
        if(!init||!query_number(q,init->initializer->expression,0,A::Uint,true)||loop.init_expression||
           !loop.condition||loop.condition->declaration)return false;
        q.index=static_cast<const VariableEntity*>(init->declared->entity);
        const auto index=[&](const Expr* e){return query_name(q,e,q.index,A::Uint,A::Uint);};
        const auto* test=query_binary(q,loop.condition->expression,TokenKind::OP_LT);
        if(!test||!index(test->left)||!query_number(q,test->right,rows,A::Uint)||
           !query_node(q,loop.iteration,ExprKind::Unary,A::Uint,A::None))return false;
        const auto& step=static_cast<const UnaryExpr&>(*loop.iteration);
        if(step.op!=TokenKind::OP_INC||!query_name(q,step.operand,q.index,A::Uint,A::None))return false;
        // Only this guarded element can feed either call. The two C
        // functions remain opaque; equality is not a strlen postcondition.
        const auto* i=search_if(loop.body);
        const auto* both=i?query_binary(q,i->condition.expression,TokenKind::OP_LAND):nullptr;
        const auto* eq=both?query_binary(q,both->left,TokenKind::OP_EQ):nullptr;
        const auto* measure=eq?query_call(q,eq->left,false):nullptr;
        const auto* compare=both?query_zero(q,both->right):nullptr;
        if(!measure||!compare||!index(query_element(q,measure->arguments[0],A::Read))||
           !query_name(q,eq->right,q.size,A::Size,A::Size)||!index(query_element(q,compare->arguments[0],A::Bytes))||
           !query_name(q,compare->arguments[1],q.arg,A::Read,A::Bytes,true)||
           !query_name(q,compare->arguments[2],q.size,A::Size,A::Size,true))return false;
        const auto* result=inert_return(i->then_branch);
        if(!query_node(q,result,ExprKind::Cast,A::Enum,A::Enum,true))return false;
        const auto& cast=static_cast<const CastExpr&>(*result);
        const auto* add=query_binary(q,cast.operand,TokenKind::OP_PLUS,A::Uint,A::Enum);
        return cast.cast==TokenKind::KW_STATIC_CAST&&cast.type&&!cast.type->declarator&&
            cast.type->specifiers.size==1&&cast.type->specifiers[0].kind==DeclSpecKind::Name&&
            expected_param_name(cast.type->specifiers[0].name,q.key->name)&&
            add&&index(add->left)&&query_number(q,add->right,1,A::Uint);
    }

    bool dormant_query_declaration(const FunctionDecl& d,const FunctionEntity* f,const Scope* scope,unsigned max_args=2,bool nullary=false) {
        if(!f||!f->is_inline||f->is_constexpr||f->is_consteval||f->nothrow||f->noexcept_pending||
           !f->defined||f->definition_location!=d.location+1||f->c_linkage||f->internal_linkage||
           f->inline_member||f->member||f->is_static||f->is_operator||f->implicit||f->explicit_object||
           f->is_virtual||f->used||f->defaulted||f->deleted||f->always_inline||f->gnu_inline||f->naked||
           f->noreturn||f->unavailable||f->overloadable||f->primary||f->templated||f->instantiated||
           f->explicit_instantiation||f->explicit_specialization||f->extern_instantiation||f->default_arguments||
           f->contracts||f->constraint_predicate||f->unanalyzed_body||f->demands||f->last_demand||
           !f->scope||f->scope->kind!=ScopeKind::Function||f->scope->parent!=scope||f->scope->entity!=f||
           !scope||scope!=f->owner||scope->kind!=ScopeKind::Namespace||
           (scope!=graph_.global&&(scope->directives||scope->parent!=graph_.global||!scope->entity||!scope->entity->name))||
           !f->body||!f->body->body||
           f->body->body!=d.body.body||d.attributes||d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||
           !binding_identity(d.declared)||!query_lookup(scope,f,false)||!checked_type(f->type)||
           summaries_||grouped_observation_||allocation_role_||analyzer_.c_source()||unexpected_enrolled_||
           expected_provider_witness_)return false;
        const auto* sig=f->type->canonical;
        const auto* decl=d.declarator;
        if(!decl||!expected_param_name(decl->name,f->name)||decl->suffixes.size!=1||decl->attributes||
           decl->nested||decl->abstract||decl->pack!=PackPosition::None||decl->c_prototype_star||
           decl->c_nested_type_attributes||sig->kind!=TypeKind::Function||sig->variadic||sig->function_cv||
           (sig->param_count?!sig->params:!nullary)||sig->param_count>max_args||!f->parameters||
           f->parameters->ellipsis||f->parameters->has_defaults||f->parameters->parameters.size!=sig->param_count)
            return false;
        const auto& suffix=decl->suffixes[0];
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||!suffix.qualifiers.empty())
            return false;
        return true;
    }
#include "sema/native_strict_text_forward.inc"
    bool dormant_text(const FunctionDecl& d,const FunctionEntity* f,const Scope* scope) {
        if(scope==graph_.global||!dormant_query_declaration(d,f,scope))return false;
        const auto* sig=f->type->canonical;
        const auto* decl=d.declarator;
        Query q;
        q.f=f;
        const bool match=sig->param_count==2;
        const auto* key=match?sig->element:sig->params[0];
        if(!enum_type(key))return false;
        q.key=static_cast<const EnumEntity*>(key->entity);
        if(q.key->owner!=scope||!q.key->definition||!q.key->definition->enumerators.size||
           q.key->definition->enumerators.size>64)return false;
        if(match) {
            if(!decl->pointers.empty()||d.specifiers.size!=2||!search_word(d.specifiers[0],TokenKind::KW_INLINE)||
               d.specifiers[1].kind!=DeclSpecKind::Name||!expected_param_name(d.specifiers[1].name,q.key->name))
                return false;
        }else if(!search_specifiers(d.specifiers,SearchType::Read,true)||
                 !cast_reference_declarator(decl,TokenKind::OP_STAR,false,true)||
                 !query_type(q,sig->element,QueryAtom::Read))return false;
        auto* b=f->scope->bindings;
        for(unsigned i=0;i<sig->param_count;++i) {
            const auto* p=f->parameters->parameters[i];
            const auto* a=p?p->declarator:nullptr;
            if(!p||p->explicit_object||p->default_argument||!a||!plain_name(a->name)||a->name->qualified()||
               !exchange_parameter(f->scope,b,a->name->last().identifier,sig->params[i])||!binding_identity(b))
                return false;
            const auto& spec=p->specifiers;
            if(match&&!i) {
                if(!cast_reference_declarator(a,TokenKind::OP_STAR,false,false)||
                   !search_specifiers(spec,SearchType::Read)||!query_type(q,sig->params[i],QueryAtom::Read))return false;
            }else {
                if(!search_scalar_declarator(a)||spec.size!=1||spec[0].kind!=DeclSpecKind::Name)return false;
                const auto* n=spec[0].name;
                if(!match) {
                    if(!expected_param_name(n,q.key->name))return false;
                }else {
                    q.services=query_namespace(q,n);
                    if(!q.services||!query_type(q,sig->params[i],QueryAtom::Size))return false;
                    const auto* entry=graph_.names.find(q.services,n->last().identifier);
                    const auto* alias=entry?entry->type:nullptr;
                    if(!alias||entry->value||!alias->introduced_by_using||!binding_identity(alias)||
                       alias->declared_in!=q.services||!same_type(alias->type,sig->params[i]))return false;
                }
            }
            if(i)q.size=b->entity;else q.arg=b->entity;
            b=b->next;
        }
        if(b)return false;
        const bool indexed=d.body.body->items.size==3;
        auto& slot=match?query_match_:indexed?query_index_:query_switch_;
        if(slot.f||!(match?query_match(q):indexed?query_index(q):query_switch(q)))return false;
        slot=q;
        return true;
    }
#include "sema/native_strict_text_services.inc"
    bool audit_dormant_text() {
        const auto& sw=query_switch_;
        const auto& idx=query_index_;
        const auto& m=query_match_;
        if(!sw.f&&!idx.f&&!m.f)return true;
        const auto fail=[&](const char* msg){unknown(UINT32_MAX,msg);return false;};
        if(!sw.f||!idx.f||!m.f||sw.key!=idx.key||m.key==idx.key||m.f->owner!=idx.f->owner||
           !m.compare||!m.measure||m.compare==m.measure||m.calls!=4||!idx.table||!m.table||idx.table==m.table)
            return fail("incomplete dormant text-query proof");
        for(const auto* f:{sw.f,idx.f,m.f}) {
            if(parser_active_&&f==parser_.spelling&&f==sw.f)continue;
            if(f==forward_query_.target&&forward_query_.forward) {
                if(!query_forward_edges())return fail("unaccounted text-query forwarder");
            }else if(f->odr_use_observations||f->demand_node||f->definition_demanded||definitions_.contains(f))
                return fail("external demand on a dormant text query");
        }
        // Neither deduplication of repeated root demands nor an additional
        // address use may conceal a foreign observer of a C callee.
        if(!query_service_edges(m))
            return fail("extra use of a dormant text-query C callee");
        unsigned seen=0;
        for(const auto* node=graph_.root_demands;node;node=node->next) {
            if(!step(UINT32_MAX))return false;
            const unsigned mask=node->function==m.compare?1:node->function==m.measure?2:0;
            if(!mask)continue;
            // Header order can place the service demand after the root.
            // Only one of those two validated nodes can be the last use.
            const auto* other=out_.dormant_text_bridges.empty()?nullptr:
                out_.dormant_text_bridges[mask==1]->demands;
            const auto* last=node->function->demand_node;
            if(!node->call||!last||(last!=node&&last!=other)||(seen&mask))
                return fail("unmatched dormant text-query call");
            seen|=mask;
        }
        if(seen!=3)return fail("missing dormant text-query call");
        out_.dormant_text_functions={sw.f,idx.f,m.f};
        if(forward_query_.ordinal)out_.dormant_text_relays.push_back(forward_query_.ordinal);
        if(forward_query_.forward)out_.dormant_text_relays.push_back(forward_query_.forward);
        out_.dormant_text_tables={idx.table,m.table};
        out_.dormant_text_callees={m.compare,m.measure};
        out_.dormant_text_calls=m.calls;
        out_.dormant_text_literals=sw.literals+idx.literals+m.literals;
        return true;
    }

// SPDX-License-Identifier: Apache-2.0
// Inside Check. A freestanding C interface can declare a borrowed table
// of strings and an inline key lookup. Prove the typed declaration pair,
// the exact two references to this table and absence of both symbols.
// No property of external memory is assumed. A runtime lookup needs a
// separate extent, lifetime and sentinel proof.
    struct BorrowedTable {
        const VariableEntity* rows=nullptr;
        const FunctionEntity* lookup=nullptr;
        const Expr* guard=nullptr;
        const Expr* start=nullptr;
    } table_;

    static bool table_pointers(const Declarator* d) {
        if(!d||d->nested||d->attributes||d->abstract||d->pack!=PackPosition::None||
           d->c_prototype_star||d->c_nested_type_attributes||d->pointers.size!=2||
           !d->suffixes.empty()||!plain_name(d->name)||d->name->qualified())return false;
        for(const auto& p:d->pointers)
            if(p.kind!=TokenKind::OP_STAR||p.alternative||p.class_name||!p.cv.empty()||p.atomic)return false;
        return true;
    }
    bool table_declaration(const SimpleDecl& d,const InitDeclarator& i,const Scope* owner) {
        const auto* b=i.declared;
        if(table_.rows||!tag_mode(owner)||owner!=graph_.global||!analyzer_.native_object_uses()||
           d.decomposition||d.attributes||d.declarators.size!=1||i.initializer||
           !search_specifiers(d.specifiers,SearchType::Mutable)||!table_pointers(i.declarator)||
           !b||b->kind!=BindingKind::Variable||b->declared_in!=owner||b->introduced_by_using||
           b->hidden||b->invisible||!b->entity||b->entity->kind!=EntityKind::Variable||
           !binding_identity(b)||!expected_param_name(i.declarator->name,b->name))return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* slot=graph_.names.find(owner,b->name);
        if(!slot||slot->value!=b||v->name!=b->name||v->owner!=owner||v->defined||!v->is_extern||
           v->is_static||v->is_inline||v->is_constexpr||v->is_thread_local||v->internal_linkage||
           !v->c_linkage||v->member||v->templ||v->constructor||v->member_initializer||
           graph_.symbol_attributes(v)||graph_.asm_label(v)||
           graph_.object_alias_index.find(v)!=PointerMap::kMissing||
           !search_type(v->type,SearchType::Table))return false;
        ++out_.lookup_identity_checks;
        table_.rows=v;
        return true;
    }
    const Entity* table_local(const FunctionEntity* f,const Decl* d,SearchType role,const Expr*& init) {
        using T=SearchType;
        if(!d||d->kind!=DeclKind::Simple||!step(d->location))return nullptr;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.decomposition||s.attributes||s.declarators.size!=1)return nullptr;
        const auto& i=s.declarators[0];
        const auto* b=i.declared;
        if(!b||!b->entity||b->entity->kind!=EntityKind::Variable||!b->declared_in||
           b->declared_in->kind!=ScopeKind::Block||!enclosing_scope(f->scope,b->declared_in)||
           !binding_identity(b)||b->kind!=BindingKind::Variable||b->entity->owner!=b->declared_in||
           !b->name||b->name!=b->entity->name||!automatic(b->entity)||!search_type(b->type,role)||
           !i.initializer||i.initializer->kind!=InitializerKind::Assign||i.initializer->array_copy||
           !i.initializer->arguments.empty()||!i.initializer->expression)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* slot=graph_.names.find(b->declared_in,b->name);
        const auto* q=i.declarator;
        if(!slot||slot->value!=b||!v->defined||v->is_constexpr||v->is_inline||v->is_mutable||
           v->is_static||v->is_extern||v->constructor||!q||!expected_param_name(q->name,b->name))return nullptr;
        if(role==T::Count) {
            if(!search_scalar_declarator(q)||s.specifiers.empty()||s.specifiers.size>3)return nullptr;
            for(const auto& part:s.specifiers)
                if(!search_word(part,TokenKind::KW_UNSIGNED)&&!search_word(part,TokenKind::KW_LONG)&&
                   !search_word(part,TokenKind::KW_INT))return nullptr;
        }else if(!search_specifiers(s.specifiers,T::Mutable)||(role==T::Table?!table_pointers(q):
                 !cast_reference_declarator(q,TokenKind::OP_STAR,false,false)))return nullptr;
        init=i.initializer->expression;
        return v;
    }
    static const Decl* table_decl(const Stmt* s) {
        return s&&s->kind==StmtKind::Declaration&&!s->selection_init?
            static_cast<const DeclarationStmt*>(s)->declaration:nullptr;
    }
    static const ConditionalLoopStmt* table_while(const Stmt* s) {
        if(!s||s->kind!=StmtKind::While||s->selection_init)return nullptr;
        const auto* w=static_cast<const ConditionalLoopStmt*>(s);
        return w->condition.declaration?nullptr:w;
    }
    bool table_null(const Stmt* s) {
        const auto* e=inert_return(s);
        return search_value(e,ExprKind::KeywordLiteral,SearchType::Null,ValueCategory::PRValue,
                            SearchType::Mutable,true)&&
            static_cast<const KeywordLiteralExpr*>(e)->keyword==TokenKind::KW_NULLPTR;
    }
    bool table_zero(const Expr* e) {
        return search_value(e,ExprKind::Literal,SearchType::Int,ValueCategory::PRValue,
            SearchType::Count,true,nullptr,true)&&!e->facts->value;
    }
    bool table_equal_sign(const Expr* e) {
        return search_value(e,ExprKind::Literal,SearchType::PlainChar,ValueCategory::PRValue,SearchType::Int)&&
            e->facts->value=='=';
    }
    const Expr* table_unary(const Expr* e,TokenKind op,SearchType role,SearchType to,bool init=false) {
        if(!search_value(e,ExprKind::Unary,role,op==TokenKind::OP_LNOT?ValueCategory::PRValue:
                         ValueCategory::LValue,to,init))return nullptr;
        const auto& u=static_cast<const UnaryExpr&>(*e);
        return u.op==op&&!u.alternative?u.operand:nullptr;
    }
    bool table_increment(const Expr* e,const Entity* v,SearchType role) {
        return search_id(table_unary(e,TokenKind::OP_INC,role,SearchType::None),v,role,SearchType::None);
    }
    bool table_at(const Expr* e,const Entity* p,const Entity* i,bool key,bool test=false) {
        using T=SearchType;
        if(!search_value(e,ExprKind::Subscript,key?T::Char:T::PlainChar,ValueCategory::LValue,
                         test?T::Bool:T::Int))return false;
        const auto& index=static_cast<const SubscriptExpr&>(*e);
        const auto type=key?T::Read:T::Mutable;
        return !index.extended_subscript&&index.multi_arguments.empty()&&
            search_id(index.base,p,type,type)&&search_id(index.index,i,T::Count,T::Count);
    }
    // Require the three short-circuit checks before dereferencing or
    // iterating. An empty key or a key containing '=' always fails.
    bool table_guard(const Stmt* s,const Entity* key) {
        using T=SearchType;
        const auto* guard=search_if(s);
        if(!guard||!table_null(guard->then_branch))return false;
        const auto* either=search_compare(guard->condition.expression,TokenKind::OP_LOR);
        const auto* first=either?search_compare(either->left,TokenKind::OP_LOR):nullptr;
        if(!first)return false;
        const auto neg=[&](const Expr* x){return table_unary(x,TokenKind::OP_LNOT,T::Bool,T::Bool);};
        table_.guard=neg(either->right);
        return search_id(neg(first->left),key,T::Read,T::Bool)&&search_read(neg(first->right),key,T::Bool)&&
            search_id(table_.guard,table_.rows,T::Table,T::Bool);
    }
    bool table_key_loop(const Stmt* s,const Entity* key,const Entity* length) {
        const auto* w=table_while(s);
        const auto* body=w?search_block(w->body,2):nullptr;
        if(!body||!table_at(w->condition.expression,key,length,true,true))return false;
        const auto* guard=search_if(body->items[0]);
        const auto* eq=guard?search_compare(guard->condition.expression,TokenKind::OP_EQ):nullptr;
        return eq&&table_at(eq->left,key,length,true)&&table_equal_sign(eq->right)&&
            table_null(guard->then_branch)&&table_increment(search_expr(body->items[1]),length,SearchType::Count);
    }
    bool table_slice(const Expr* e,const Entity* row,const Entity* index) {
        using T=SearchType;
        if(!search_value(e,ExprKind::Binary,T::Mutable,ValueCategory::PRValue,T::Mutable,true))return false;
        const auto& limit=static_cast<const BinaryExpr&>(*e);
        if(limit.op!=TokenKind::OP_PLUS||
           !search_value(limit.left,ExprKind::Binary,T::Mutable,ValueCategory::PRValue,T::Mutable)||
           !search_value(limit.right,ExprKind::Literal,T::Int,ValueCategory::PRValue,T::Int)||
           limit.right->facts->value!=1)return false;
        const auto& plus=static_cast<const BinaryExpr&>(*limit.left);
        return plus.op==TokenKind::OP_PLUS&&search_id(plus.left,row,T::Mutable,T::Mutable)&&
            search_id(plus.right,index,T::Count,T::Count);
    }
    bool table_scan(const FunctionEntity* f,const Stmt* s,const Entity* key,const Entity* length) {
        using T=SearchType;
        if(!s||s->kind!=StmtKind::For||s->selection_init)return false;
        const auto& loop=static_cast<const ForStmt&>(*s);
        const auto* body=search_block(loop.body,4);
        if(!body||!loop.condition||loop.condition->declaration||loop.init_expression)return false;
        const auto* cursor=table_local(f,loop.init_declaration,T::Table,table_.start);
        if(!cursor||!search_id(table_.start,table_.rows,T::Table,T::Table,true)||
           !search_id(table_unary(loop.condition->expression,TokenKind::OP_STAR,T::Mutable,T::Bool),
                      cursor,T::Table,T::Table)||!table_increment(loop.iteration,cursor,T::Table))return false;
        const Expr* init=nullptr;
        const auto* row=table_local(f,table_decl(body->items[0]),T::Mutable,init);
        if(!row||!search_id(table_unary(init,TokenKind::OP_STAR,T::Mutable,T::Mutable,true),
                            cursor,T::Table,T::Table))return false;
        const auto* index=table_local(f,table_decl(body->items[1]),T::Count,init);
        if(!index||index==length||!table_zero(init))return false;
        const auto* w=table_while(body->items[2]);
        const auto* match=search_if(body->items[3]);
        if(!w||!match||!table_increment(search_expr(w->body),index,T::Count))return false;
        const auto condition=[&](const Expr* e,TokenKind compare) -> const BinaryExpr* {
            const auto* both=search_compare(e,TokenKind::OP_LAND);
            const auto* size=both?search_compare(both->left,compare):nullptr;
            const auto* bytes=both?search_compare(both->right,TokenKind::OP_EQ):nullptr;
            if(!size||!bytes||!search_id(size->left,index,T::Count,T::Count)||
               !search_id(size->right,length,T::Count,T::Count)||!table_at(bytes->left,row,index,false))
                return nullptr;
            return bytes;
        };
        const auto* pair=condition(w->condition.expression,TokenKind::OP_LT);
        const auto* end=condition(match->condition.expression,TokenKind::OP_EQ);
        return pair&&end&&table_at(pair->right,key,index,true)&&table_equal_sign(end->right)&&
            table_slice(inert_return(match->then_branch),row,index);
    }
    bool table_lookup(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        using T=SearchType;
        if(!table_.rows||table_.lookup||!tag_mode(owner)||owner!=graph_.global||
           !f||f->owner!=owner||!f->c_linkage||f->member||f->internal_linkage||f->is_constexpr||
           f->is_operator||f->is_static||f->used||f->definition_demanded||f->demands||f->last_demand||
           f->odr_use_observations||f->primary||f->contracts||f->constraint_predicate||
           f->default_arguments||f->defaulted||f->denotes||f->always_inline||f->gnu_inline||
           f->unavailable||f->overloadable||graph_.symbol_attributes(f)||
           f->definition_location!=d.location+1||!byte_definition(d,f))return false;
        const auto* b=d.declared;
        const auto* sig=f->type->canonical;
        const auto* q=d.declarator;
        if(!b||b->entity!=f||f->name!=b->name||b->declared_in!=owner||b->introduced_by_using||
           b->hidden||b->invisible||b->kind!=BindingKind::Function||f->scope->parent!=owner||
           sig->param_count!=1||!sig->params||!search_type(sig->element,T::Mutable)||
           !search_type(sig->params[0],T::Read)||!search_specifiers(d.specifiers,T::Mutable,true)||
           !cast_reference_declarator(q,TokenKind::OP_STAR,false,true)||
           !expected_param_name(q->name,b->name))return false;
        const auto* slot=graph_.names.find(owner,b->name);
        const auto& suffix=q->suffixes[0];
        if(!slot||!slot->functions||slot->functions->binding!=b||slot->functions->next||
           suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||
           suffix.qualifiers.size!=1||suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||
           suffix.qualifiers[0].has_operand||suffix.qualifiers[0].noexcept_operand||
           f->parameters->ellipsis||f->parameters->has_defaults)return false;
        const auto* arg=f->parameters->parameters[0];
        const auto* param=f->scope->bindings;
        if(!search_specifiers(arg->specifiers,T::Read)||
           !cast_reference_declarator(arg->declarator,TokenKind::OP_STAR,false,false)||
           !exchange_parameter(f->scope,param,arg->declarator->name->last().identifier,sig->params[0])||
           !binding_identity(param)||param->next)return false;
        const auto& body=d.body.body->items;
        const Expr* init=nullptr;
        if(body.size!=5||!table_guard(body[0],param->entity))return false;
        const auto* length=table_local(f,table_decl(body[1]),T::Count,init);
        if(!length||!table_zero(init)||!table_key_loop(body[2],param->entity,length)||
           !table_scan(f,body[3],param->entity,length)||!table_null(body[4]))return false;
        table_.lookup=f;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool audit_table() {
        if(!table_.rows)return true;
        const auto* objects=analyzer_.native_object_uses();
        const auto* calls=analyzer_.native_function_uses();
        if(!table_.lookup||!table_.start||!table_.guard||table_.start==table_.guard||
           !objects||!calls||objects->size()+calls->size()>budget_)return false;
        budget_-=objects->size()+calls->size();
        unsigned guard=0,start=0;
        for(const auto& use:*objects)if(use.variable==table_.rows) {
            if(use.expression==table_.guard)++guard;
            else if(use.expression==table_.start)++start;
            else return false;
        }
        if(guard!=1||start!=1)return false;
        for(const auto& use:*calls)
            if(use.target==table_.lookup||use.caller==table_.lookup)return false;
        out_.borrowed_table=table_.rows;
        out_.borrowed_lookup=table_.lookup;
        out_.borrowed_table_uses=guard+start;
        return true;
    }

// SPDX-License-Identifier: Apache-2.0
// All pointers entering the private matcher come from the selected reader
// and one of the finite static keys. Keep the actual parameter identities.
    struct ParserFrame {
        const Entity *bytes=nullptr,*size=nullptr,*start=nullptr,*key=nullptr,*exact=nullptr;
        const Entity *cursor=nullptr,*prefix=nullptr;
    };
    using PA=QueryAtom;
    using PK=TokenKind;
    using PP=NativeParserPhase;
    using PO=NativeParserOffset;
    NativeParserSource parser_;
    bool parser_signature(const FunctionDecl* d,const FunctionEntity* f,bool helper,const Entity** args) {
        if(!d||!f||!f->defined||!f->body||!f->body->body||f->body->body->selection_init||
           f->definition_location!=d->location+1||f->internal_linkage!=helper||f->nothrow!=helper||
           f->noexcept_pending||bool(f->exception_spec)!=helper||graph_.throw_specification(f)||
           f->member||f->templated||f->instantiated||f->primary||f->c_linkage||f->is_inline||
           f->is_constexpr||f->is_consteval||f->is_static||f->is_operator||f->explicit_object||
           f->used||f->naked||f->gnu_inline||f->always_inline||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->implicit||f->is_virtual||f->noreturn||
           f->unavailable||f->deleted||f->defaulted||f->overloadable||f->default_arguments||
           f->contracts||f->constraint_predicate||f->unanalyzed_body||f->demands||f->last_demand||
           !f->scope||f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||f->scope->parent!=f->owner||
           !f->owner||f->owner->kind!=ScopeKind::Namespace||!query_lookup(f->owner,f,false)||
           d->attributes||d->body.body!=f->body->body||d->body.ctor_initializer||d->body.try_block||
           d->body.reserved_call||!binding_identity(d->declared)||d->declared->entity!=f||
           d->declared->declared_in!=f->owner||!explicit_abi_supported(f)||!checked_type(f->type)||
           !definitions_.contains(f)||definitions_.at(f).body!=&d->body||!step(d->location))return false;
        const auto* sig=f->type->canonical;
        const auto* w=d->declarator;
        if(d->specifiers.size!=1u+helper||!search_word(d->specifiers[helper],PK::KW_BOOL)||
           (helper&&!search_word(d->specifiers[0],PK::KW_STATIC))||
           !w||!expected_param_name(w->name,f->name)||!w->pointers.empty()||w->suffixes.size!=1||
           w->attributes||w->nested||w->abstract||w->pack!=PackPosition::None||w->c_prototype_star||
           w->c_nested_type_attributes||sig->kind!=TypeKind::Function||sig->variadic||sig->function_cv||
           !pair_bool(sig->element)||sig->param_count!=(helper?5u:2u)||!sig->params||!f->parameters||
           f->parameters->ellipsis||f->parameters->has_defaults||f->parameters->parameters.size!=sig->param_count)
            return false;
        const auto& suffix=w->suffixes[0];
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||
           suffix.qualifiers.size!=unsigned(helper)||(helper&&
           (suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].noexcept_operand)))
            return false;
        const auto* b=f->scope->bindings;
        for(unsigned i=0;i<sig->param_count;++i) {
            const auto* p=f->parameters->parameters[i];
            const auto* a=p?p->declarator:nullptr;
            const auto* t=sig->params[i];
            if(!p||p->explicit_object||p->default_argument||!a||!plain_name(a->name)||a->name->qualified()||
               !exchange_parameter(f->scope,b,a->name->last().identifier,t)||!binding_identity(b))return false;
            if(helper) {
                if(i==0||i==3) {
                    if(!search_type(t,SearchType::Read)||!search_specifiers(p->specifiers,SearchType::Read)||
                       !cast_reference_declarator(a,PK::OP_STAR,false,false))return false;
                }else if(!search_scalar_declarator(a)||p->specifiers.size!=1||
                         (i==4?!pair_bool(t)||!search_word(p->specifiers[0],PK::KW_BOOL):
                          !query_type(query_switch_,t,PA::Size)||p->specifiers[0].kind!=DeclSpecKind::Name))
                    return false;
            }else {
                if(!cast_reference_declarator(a,PK::OP_AMP,false,false)||!checked_type(t)||
                   t->kind!=TypeKind::LValueReference||t->cv)return false;
                if(!i) {
                    if(!string_const_ref(t)||p->specifiers.size!=2||!search_word(p->specifiers[0],PK::KW_CONST)||
                       p->specifiers[1].kind!=DeclSpecKind::Name)return false;
                }else if(!query_type(query_switch_,t->element,PA::Enum)||p->specifiers.size!=1||
                         p->specifiers[0].kind!=DeclSpecKind::Name||
                         !expected_param_name(p->specifiers[0].name,query_switch_.key->name))return false;
            }
            args[i]=b->entity;
            b=b->next;
        }
        return !b;
    }
    const VariableEntity* parser_local(const FunctionEntity* f,const Stmt* s,PA type,
                                        bool con,const Expr*& value) {
        if(!s||s->kind!=StmtKind::Declaration||!step(s->location))return nullptr;
        const auto* decl=static_cast<const DeclarationStmt*>(s)->declaration;
        if(!decl||decl->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        if(d.attributes||d.decomposition||d.declarators.size!=1)return nullptr;
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* a=x.declarator;
        const auto* init=x.initializer;
        if(!b||!b->name||!b->declared_in||b->declared_in->kind!=ScopeKind::Block||
           !enclosing_scope(f->scope,b->declared_in)||!binding_identity(b)||b->kind!=BindingKind::Variable||
           b->entity->kind!=EntityKind::Variable||b->entity->owner!=b->declared_in||b->entity->name!=b->name||
           !a||!expected_param_name(a->name,b->name)||!init||init->kind!=InitializerKind::Assign||
           init->array_copy||!init->arguments.empty()||init->array_element||init->parenthesized_aggregate||
           !init->expression||!automatic(b->entity))return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* lookup=graph_.names.find(b->declared_in,b->name);
        if(!lookup||lookup->value!=b||!same_type(v->type,b->type)||!v->defined||v->is_constexpr||
           v->is_inline||v->is_mutable||v->alignment_request||v->c_scope_cleanup||v->uninitialized||
           v->constructor||v->asm_gpr||graph_.symbol_attributes(v)||graph_.asm_label(v))return nullptr;
        if(type==PA::Read) {
            if(con||!search_specifiers(d.specifiers,SearchType::Read)||
               !cast_reference_declarator(a,PK::OP_STAR,false,false)||!query_type(query_switch_,v->type,type))
                return nullptr;
        }else if(type!=PA::Size||v->type->cv!=(con?kConst:0)||!wide_unsigned(v->type)||
                 !search_scalar_declarator(a)||d.specifiers.size!=1u+con||
                 d.specifiers[con].kind!=DeclSpecKind::Name||
                 (con&&!search_word(d.specifiers[0],PK::KW_CONST)))return nullptr;
        value=init->expression;
        return v;
    }
    bool parser_bool(const Expr* e,bool value) {
        return query_node(query_switch_,e,ExprKind::KeywordLiteral,PA::Bool,PA::Bool,true)&&
            static_cast<const KeywordLiteralExpr*>(e)->keyword==(value?PK::KW_TRUE:PK::KW_FALSE);
    }
    const BinaryExpr* parser_binary(const Expr* e,PK op,PA type=PA::Bool,bool init=false) {
        const auto* b=query_binary(query_switch_,e,op,type,type,init);
        return b&&!b->alternative?b:nullptr;
    }
    const Expr* parser_not(const Expr* e) {
        if(!e||e->kind!=ExprKind::Unary||!plain_prvalue(e)||e->facts->flags||e->facts->entity||
           !pair_bool(e->facts->type)||!pair_conversion(e,LvalueTransform::None,false)||!step(e->location))
            return nullptr;
        const auto& u=static_cast<const UnaryExpr&>(*e);
        return u.op==PK::OP_LNOT&&!u.alternative?u.operand:nullptr;
    }
    bool parser_size(const Expr* e,const Entity* v,bool init=false) {
        if(!v||!wide_unsigned(v->type))return false;
        if(!v->type->cv)return query_name(query_switch_,e,v,PA::Size,PA::Size,init);
        const auto* f=e?e->facts:nullptr;
        const auto* c=f?f->conversion:nullptr;
        return f&&e->kind==ExprKind::Id&&unqualified_id(e,v->name)&&f->entity==v&&!f->flags&&
            f->category==ValueCategory::LValue&&same_type(v->type,f->type)&&step(e->location)&&
            pair_standard(c)&&!c->argument&&!c->constructor&&!c->rvalue_reference&&c->initialization==init&&
            c->first==LvalueTransform::LvalueToRvalue&&c->second==ValueConversion::None&&
            same_type(c->target,v->type->unqualified)&&same_type(c->result,c->target);
    }
    bool parser_increment(const Stmt* s,const Entity* v) {
        const auto* e=search_expr(s);
        if(!query_node(query_switch_,e,ExprKind::Unary,PA::Size,PA::None))return false;
        const auto& u=static_cast<const UnaryExpr&>(*e);
        return u.op==PK::OP_INC&&!u.alternative&&query_name(query_switch_,u.operand,v,PA::Size,PA::None);
    }
    bool parser_character(const Expr* e,uint32_t& value) {
        if(!search_value(e,ExprKind::Literal,SearchType::PlainChar,ValueCategory::PRValue,SearchType::Int)||
           e->facts->value>127||!int32(e->facts->conversion->result))return false;
        const auto& t=static_cast<const LiteralExpr&>(*e);
        if(t.floating||t.imaginary||t.has_string_value||t.bit_int)return false;
        value=static_cast<uint32_t>(e->facts->value);
        return true;
    }
    bool parser_byte(const Expr* e,const Entity* bytes,const Entity* i,const Entity* base=nullptr) {
        if(!search_value(e,ExprKind::Subscript,SearchType::Char,ValueCategory::LValue,SearchType::Int)||
           !int32(e->facts->conversion->result))return false;
        const auto& sub=static_cast<const SubscriptExpr&>(*e);
        if(sub.extended_subscript||!sub.multi_arguments.empty()||
           !query_name(query_switch_,sub.base,bytes,PA::Read,PA::Read))return false;
        if(!base)return parser_size(sub.index,i);
        const auto* sum=parser_binary(sub.index,PK::OP_PLUS,PA::Size);
        return sum&&parser_size(sum->left,base)&&parser_size(sum->right,i);
    }

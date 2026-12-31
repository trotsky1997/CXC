// SPDX-License-Identifier: Apache-2.0
// Only exact member comparisons of the two already-verified fields.
// No selected comparison or element operation is admitted by this rule.
    bool inert_record_member(const ClassEntity* c,const Binding* b,const FunctionEntity* f,uint32_t location) {
        return f&&b&&b->kind==BindingKind::Function&&b->access==Access::Public&&!b->introduced_by_using&&
            b->declared_in==c->scope&&!b->hidden&&!b->invisible&&binding_identity(b)&&f->has_implicit_object()&&
            f->owner==c->scope&&f->name==b->name&&!f->is_virtual&&f->is_constexpr&&!f->is_consteval&&
            !f->is_explicit&&f->defined&&f->definition_location==location+1&&f->inline_member&&f->is_inline&&
            !f->implicit&&!f->defaulted&&!f->deleted&&!f->instantiated&&!f->primary&&!PatternOf(f)&&!ArgumentsOf(f)&&
            !f->explicit_specialization&&!f->explicit_instantiation&&!f->extern_instantiation&&
            f->instantiation==FactState::NotStarted&&!f->unanalyzed_body&&!f->used&&!f->definition_demanded&&
            !f->demand_node&&!f->demands&&!f->last_demand&&!f->exception_spec&&!f->noexcept_pending&&
            !f->default_arguments&&explicit_abi_supported(f);
    }
    static bool record_operation(const Expr* e,TokenKind op,const Identifier* field,const Identifier* parameter,
                                 bool reverse=false) {
        if(!e||e->kind!=ExprKind::Binary||e->facts)return false;
        const auto& binary=static_cast<const BinaryExpr&>(*e);
        const auto* own=reverse?binary.right:binary.left;
        const auto* other=reverse?binary.left:binary.right;
        if(binary.op!=op||!own||own->kind!=ExprKind::Id||own->facts||!unqualified_id(own,field)||
           !other||other->kind!=ExprKind::Member||other->facts)return false;
        const auto& access=static_cast<const MemberExpr&>(*other);
        return access.op==TokenKind::OP_DOT&&expected_param_name(access.member,field)&&
            access.base&&access.base->kind==ExprKind::Id&&!access.base->facts&&unqualified_id(access.base,parameter);
    }
    static const Expr* inert_return(const Stmt* s) {
        return s&&s->kind==StmtKind::Return?static_cast<const ValueStmt*>(s)->value:nullptr;
    }
    static bool inert_bool_literal(const Expr* e,bool value) {
        return e&&!e->facts&&e->kind==ExprKind::KeywordLiteral&&
            static_cast<const KeywordLiteralExpr*>(e)->keyword==(value?TokenKind::KW_TRUE:TokenKind::KW_FALSE);
    }
    static const IfStmt* inert_branch(const Stmt* s) {
        if(!s||s->kind!=StmtKind::If)return nullptr;
        const auto* branch=static_cast<const IfStmt*>(s);
        return !branch->is_constexpr&&branch->consteval_kind==IfStmt::Consteval::None&&!branch->constexpr_value&&
            branch->condition.expression&&!branch->condition.declaration&&branch->then_branch&&!branch->else_branch?branch:nullptr;
    }
    bool record_comparison_body(const FunctionBody& body,const ClassEntity* c,const Identifier* parameter,TokenKind op) {
        const bool equal=op==TokenKind::OP_EQ;
        if(body.try_block||body.reserved_call||body.ctor_initializer||!body.body||body.body->function_body_syntax!=kOrdinaryReturn||
           body.body->items.size!=(equal?2u:3u))return false;
        const auto& items=body.body->items;
        const auto* first=c->members->variable->name;
        const auto* second=c->last_member->variable->name;
        if(parameter==first||parameter==second)return false;
        const auto* test=inert_branch(items[0]);
        if(!test||!record_operation(test->condition.expression,op,first,parameter))return false;
        if(equal) {
            if(!inert_bool_literal(inert_return(items[1]),false))return false;
        }else {
            const auto* reverse=inert_branch(items[1]);
            if(!inert_bool_literal(inert_return(test->then_branch),true)||!reverse||
               !record_operation(reverse->condition.expression,op,first,parameter,true)||
               !inert_bool_literal(inert_return(reverse->then_branch),false))return false;
        }
        const auto* e=inert_return(equal?test->then_branch:items[2]);
        if(!e||e->kind!=ExprKind::Cast||e->facts)return false;
        const auto& cast=static_cast<const CastExpr&>(*e);
        const auto* target=cast.type;
        return cast.cast==TokenKind::KW_STATIC_CAST&&target&&target->specifiers.size==1&&
            target->specifiers[0].kind==DeclSpecKind::Keyword&&target->specifiers[0].keyword==TokenKind::KW_BOOL&&
            selector_empty_declarator(target->declarator)&&record_operation(cast.operand,op,second,parameter);
    }
    bool record_comparison(const Decl* decl,const ClassEntity* c,TokenKind op) {
        if(!decl||decl->kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(*decl);
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* fn=d.declarator;
        const ConstraintPredicate* constraint=nullptr;
        if(!inert_record_member(c,b,f,d.location)||!f->is_operator||f->operator_token!=op||f->constructor||
           f->templated||HeadOf(f)||f->template_parameters||f->body!=&d.body||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,constraint)||constraint||
           d.attributes||d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[1].kind!=DeclSpecKind::Keyword||
           d.specifiers[1].keyword!=TokenKind::KW_BOOL||!fn||fn->attributes||fn->abstract||fn->nested||
           fn->pack!=PackPosition::None||!fn->pointers.empty()||fn->suffixes.size!=1||
           !fn->name||fn->name->qualified()||fn->name->components.size!=1)return false;
        const auto& id=fn->name->last();
        const auto* entry=f->name?graph_.names.find(c->scope,f->name):nullptr;
        if(id.kind!=NameComponentKind::Operator||id.op!=op||id.has_arguments||id.template_keyword||id.alternative||
           !entry||entry->value!=b||!entry->functions||entry->functions->next||entry->functions->binding!=b)return false;
        const auto* t=f->type;
        const auto* sig=f->signature;
        if(!checked_type(t)||t->kind!=TypeKind::Function||t->cv||t->function_cv!=kConst||t->variadic||
           !scalar(t->element)||t->element->cv||t->element->fundamental!=FundamentalType::Bool||
           t->param_count!=1||!t->params||!checked_type(sig)||sig->kind!=TypeKind::Function||sig->function_cv!=kConst||
           !sig->element||!IsVoid(sig->element)||sig->param_count!=1||!sig->params||!same_type(sig->params[0],t->params[0]))return false;
        const auto& suffix=fn->suffixes[0];
        const auto* params=f->parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Cv||suffix.qualifiers[0].token!=TokenKind::KW_CONST||
           suffix.parameters!=params||!params||params->parameters.size!=1||params->ellipsis||params->has_defaults)return false;
        const auto* arg=params->parameters[0];
        const auto* ref=t->params[0];
        if(!arg||arg->default_argument||arg->explicit_object||arg->specifiers.size!=2||
           arg->specifiers[0].kind!=DeclSpecKind::Keyword||arg->specifiers[0].keyword!=TokenKind::KW_CONST||
           arg->specifiers[1].kind!=DeclSpecKind::Name||!expected_param_name(arg->specifiers[1].name,c->name)||
           !cast_reference_declarator(arg->declarator,TokenKind::OP_AMP,false,false)||
           ref->kind!=TypeKind::LValueReference||ref->cv||!checked_type(ref->element)||ref->element->cv!=kConst||
           !same_type(ref->element->unqualified,c->type))return false;
        const auto* parameter=arg->declarator->name->last().identifier;
        const auto* scope=f->scope;
        const auto* block=scope?scope->children:nullptr;
        return scope&&scope->kind==ScopeKind::Function&&scope->entity==f&&scope->parent==c->scope&&
            exchange_parameter(scope,scope->bindings,parameter,ref)&&scope->bindings->dependent&&!scope->bindings->next&&
            block&&block->kind==ScopeKind::Block&&block->parent==scope&&!block->next_sibling&&!block->bindings&&
            record_comparison_body(d.body,c,parameter,op);
    }

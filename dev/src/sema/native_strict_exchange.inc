// SPDX-License-Identifier: Apache-2.0
// Uninstantiated exchange patterns. Verifying the declaration never
// establishes constraint satisfaction, move semantics or union lifetime.
    bool exchange_unqualified(const Expr* e,const ConstraintPredicate* predicate,const Identifier* type) {
        const auto* owner=predicate->owner;
        const auto* n=expected_id(e);
        const auto* cls=expected_predicate(n,owner,2,type);
        const auto it=same_type_patterns_.find(cls);
        if(it==same_type_patterns_.end()||!it->second.partial||n->last().identifier!=predicate_value_name(cls))return false;
        const auto& arg=n->components[0].arguments[1];
        if(arg.pack||!arg.type||arg.expression)return false;
        const auto* alias=transform_name(arg.type);
        const auto* cv=transform_named_alias(alias,owner);
        const auto ci=cv_compositions_.find(cv);
        if(ci==cv_compositions_.end()||ci->second.ref_first||
           !selector_written_type_arg(alias->last().arguments[0],type))return false;
        for(const auto* id:{cls->name,alias->last().identifier}) {
            const auto* entry=graph_.names.find(owner,id);
            if(id==type||!entry||entry->value||graph_.names.find(predicate->prototype,id))return false;
        }
        return true;
    }
    bool exchange_layout(const Expr* e,const Identifier* type,bool alignment) {
        const auto* eq=expected_binary(e,TokenKind::OP_EQ);
        if(!eq||!eq->left||!expected_literal(eq->right,"8"))return false;
        if(alignment) {
            if(eq->left->kind!=ExprKind::TypeTrait)return false;
            const auto& x=static_cast<const TypeTraitExpr&>(*eq->left);
            return x.keyword==TokenKind::KW_ALIGNOF&&!x.operand&&expected_param_name(transform_name(x.type),type);
        }
        if(eq->left->kind!=ExprKind::Sizeof)return false;
        const auto& x=static_cast<const SizeofExpr&>(*eq->left);
        return x.type?(!x.operand&&expected_param_name(transform_name(x.type),type)):
            x.parenthesized&&expected_param_name(expected_id(x.operand),type);
    }
    bool exchange_trait(const Expr* e,const Identifier* type,GnuTrait kind,const Identifier* other=nullptr) {
        if(!e||e->kind!=ExprKind::BuiltinTrait||e->facts)return false;
        const auto& trait=static_cast<const BuiltinTraitExpr&>(*e);
        const bool assign=kind==GnuTrait::IsTriviallyAssignable||kind==GnuTrait::IsNothrowAssignable;
        const bool binary=assign||kind==GnuTrait::IsTriviallyConstructible||kind==GnuTrait::IsNothrowConstructible;
        if(trait.trait!=kind||trait.operand||trait.types.size!=(binary?2u:1u))return false;
        for(uint32_t i=0;i<trait.types.size;++i) {
            const auto* x=trait.types[i];
            if(!x||x->specifiers.size!=1||x->specifiers[0].kind!=DeclSpecKind::Name||
               !expected_param_name(x->specifiers[0].name,i&&other?other:type))return false;
            if(i||assign) {
                if(!cast_reference_declarator(x->declarator,i?TokenKind::OP_LAND:TokenKind::OP_AMP,true,false))return false;
            }else if(!selector_empty_declarator(x->declarator))return false;
        }
        return true;
    }
    bool exchange_constraints(const ConstraintPredicate* predicate,const Identifier* type,bool& moving) {
        // Parse the existing left-associated AST only. No normalization,
        // evaluation or lookup of a specialization is requested here.
        const Expr* terms[10]={};
        unsigned first=9;
        const auto* e=bare(predicate->trailing);
        while(const auto* op=expected_binary(e,TokenKind::OP_LAND)) {
            if(!first||!op->right||!step(op->location))return false;
            terms[first--]=op->right;e=op->left;
        }
        // Two terms for an enum, ten for the fixed size union.
        if(first!=8&&first!=0)return false;
        moving=first==0;
        if(!exchange_trait(e,type,moving?GnuTrait::IsUnion:GnuTrait::IsEnum)||
           !exchange_unqualified(terms[first+1],predicate,type))return false;
        if(!moving)return true;
        if(!exchange_layout(terms[2],type,false)||!exchange_layout(terms[3],type,true))return false;
        constexpr GnuTrait traits[]={GnuTrait::IsTriviallyCopyable,GnuTrait::IsTriviallyConstructible,
            GnuTrait::IsTriviallyAssignable,GnuTrait::IsTriviallyDestructible,
            GnuTrait::IsNothrowConstructible,GnuTrait::IsNothrowAssignable};
        for(unsigned i=0;i<6;++i)if(!exchange_trait(terms[4+i],type,traits[i]))return false;
        return true;
    }
    bool exchange_parameter(const Scope* scope,const Binding* b,const Identifier* name,const Type* type) {
        const auto* entry=graph_.names.find(scope,name);
        return b&&entry&&entry->value==b&&b->kind==BindingKind::Parameter&&b->declared_in==scope&&
            b->name==name&&b->entity&&b->entity->kind==EntityKind::Parameter&&b->entity->name==name&&
            b->entity->owner==scope&&same_type(b->type,b->entity->type)&&same_type(b->type,type);
    }
    bool direct_namespace_qualification(const Name* n,const Scope* owner,const Scope* block,uint32_t location) {
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=3||
           !owner->parent||owner->parent->parent!=graph_.global)return false;
        for(unsigned i=0;i<2;++i) {
            const auto* scope=i?owner:owner->parent;
            const auto& part=n->components[i];
            const auto* name=part.identifier;
            if(!name||part.kind!=NameComponentKind::Identifier||part.has_arguments||part.template_keyword||
               scope->kind!=ScopeKind::Namespace||!scope->entity||
               scope->entity->kind!=EntityKind::Namespace||scope->entity->name!=name)return false;
            const auto* entry=graph_.names.find(scope->parent,name);
            const auto* b=entry?entry->type:nullptr;
            if(!b||b->kind!=BindingKind::Namespace||b->entity!=scope->entity||b->declared_in!=scope->parent||
               static_cast<const NamespaceEntity*>(b->entity)->scope!=scope)return false;
        }
        // The first component is relative. Reject any nearer declaration
        // or using-directive that could change the route to the namespace.
        for(const auto* s=block;s!=graph_.global;s=s->parent) {
            if(!s||!step(location)||s->directives||graph_.names.find(s,n->components[0].identifier))return false;
        }
        return true;
    }
    // Require a qualified, unique function already checked as the
    // reference-removal cast. A forwarding overload is not interchangeable.
    const FunctionEntity* exchange_move(const Expr* callee,const Scope* owner,const Scope* block) {
        if(!callee||callee->kind!=ExprKind::Id||callee->facts||callee->adl_only)return nullptr;
        const auto* n=expected_id(callee);
        if(!plain_name(n)||!direct_namespace_qualification(n,owner,block,callee->location))return nullptr;
        const auto* entry=graph_.names.find(owner,n->last().identifier);
        const auto* list=entry?entry->functions:nullptr;
        if(!list||list->next||!list->binding||list->binding->introduced_by_using)return nullptr;
        const auto* f=function(list->binding);
        const auto found=inert_functions_.find(f);
        return f&&f->owner==owner&&f->name==n->last().identifier&&found!=inert_functions_.end()&&
            found->second.role==InertRole::RemoveReference?f:nullptr;
    }
    bool exchange_body(const FunctionDecl& d,const FunctionEntity* f,const TemplateParameterEntity* p,InertRole role,
                       const ConstraintPredicate* predicate=nullptr) {
        const bool replace=role==InertRole::ReplaceExchange;
        const bool pointer=role==InertRole::PointerExchange;
        const bool imported=role==InertRole::MoveExchange;
        const auto& body=d.body;
        if(f->body!=&body||body.try_block||body.ctor_initializer||body.reserved_call||!body.body||
           body.body->items.size!=3||body.body->function_body_syntax!=(replace?kOrdinaryReturn:0))return false;
        const auto* block=f->scope->children;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->next_sibling||
           block->children||!block->bindings||block->bindings->next)return false;
        const auto* s=body.body->items[0];
        if(!s||s->kind!=StmtKind::Declaration||!step(s->location))return false;
        const auto* decl=static_cast<const DeclarationStmt*>(s)->declaration;
        if(!decl||decl->kind!=DeclKind::Simple)return false;
        const auto& local=static_cast<const SimpleDecl&>(*decl);
        if(local.attributes||local.decomposition||local.declarators.size!=1||local.specifiers.size!=1||
           local.specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(local.specifiers[0].name,p->name))return false;
        const auto& x=local.declarators[0];
        const auto* b=x.declared;
        const auto* var=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        const auto* q=x.declarator;
        const auto* init=x.initializer;
        if(!var||!var->name||var->owner!=block||var->is_static||var->is_extern||var->is_thread_local||
           var->is_constexpr||var->member||var->structured_binding||var->constructor||var->c_scope_cleanup||
           b!=block->bindings||b->kind!=BindingKind::Variable||b->declared_in!=block||b->name!=var->name||
           !same_type(b->type,var->type)||!same_type(var->type,pointer?f->type->params[0]->element:p->type)||
           !q||q->attributes||q->nested||q->abstract||q->pack!=PackPosition::None||
           (pointer?!cast_reference_declarator(q,TokenKind::OP_STAR,false,false):!q->pointers.empty())||
           !q->suffixes.empty()||!expected_param_name(q->name,var->name)||!init||
           (imported?(init->kind!=InitializerKind::Parenthesized||init->arguments.size!=1||init->expression):
            (init->kind!=InitializerKind::Assign||!init->arguments.empty())))return false;
        const auto* entry=graph_.names.find(block,var->name);
        const auto* a=f->scope->bindings;
        if(!entry||entry->value!=b||var->name==a->name||var->name==a->next->name)return false;
        const Identifier* names[]={a->name,a->next->name,var->name};
        const FunctionEntity* helper=nullptr;
        for(unsigned i=0;i<3;++i) {
            const Expr* rhs=imported?init->arguments[0]:init->expression;
            if(i==2&&replace)rhs=inert_return(body.body->items[2]);
            else if(i) {
                const auto* stmt=body.body->items[i];
                if(!stmt||stmt->kind!=StmtKind::Expression||!step(stmt->location))return false;
                const auto* e=static_cast<const ExpressionStmt*>(stmt)->expression;
                if(!e||e->kind!=ExprKind::Assign||e->facts)return false;
                const auto& op=static_cast<const BinaryExpr&>(*e);
                if(op.op!=TokenKind::OP_ASS||!op.left||op.left->kind!=ExprKind::Id||op.left->facts||
                   !unqualified_id(op.left,names[i-1]))return false;
                rhs=op.right;
            }
            if(i==1&&replace) {
                if(!helper||!factory_argument(rhs,f,helper->owner,HeadOf(f)->parameters[1]->name,names[i]))return false;
                const auto* qualified=expected_id(static_cast<const CallExpr&>(*rhs).callee);
                if(!element_namespace(block,qualified,f->owner,1,1,f->definition_ordinal))return false;
                continue;
            }
            if(imported||role==InertRole::UnionExchange||(replace&&!i)) {
                if(!rhs||rhs->kind!=ExprKind::Call||rhs->facts)return false;
                const auto& call=static_cast<const CallExpr&>(*rhs);
                const auto* move=imported||replace?imported_move(call.callee,f->owner,block,f->definition_ordinal):
                    exchange_move(call.callee,f->owner,block);
                if(!move||(helper&&move!=helper)||call.arguments.size!=1)return false;
                helper=move;rhs=call.arguments[0];
            }
            if(!rhs||rhs->kind!=ExprKind::Id||rhs->facts||!unqualified_id(rhs,names[i]))return false;
        }
        return !imported||(helper&&predicate&&move_exchange_constraints(predicate,p->name,helper->owner,f->definition_ordinal));
    }
    bool exchange_signature(const FunctionDecl& d,const FunctionEntity* f,const TemplateParameterEntity* p,
                            const ConstraintPredicate* predicate) {
        const auto* t=f->type;
        const auto* fn=d.declarator;
        if(!t||t->kind!=TypeKind::Function||t->cv||t->variadic||t->target!=target_model::Target::Linux||
           t->param_count!=2||!t->params||!scalar(t->element,true)||!IsVoid(t->element)||!same_type(t,f->signature)||
           d.attributes||d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[1].kind!=DeclSpecKind::Keyword||
           d.specifiers[1].keyword!=TokenKind::KW_VOID||!fn||fn->attributes||fn->abstract||fn->nested||
           fn->pack!=PackPosition::None||!fn->pointers.empty()||fn->suffixes.size!=1||
           !expected_param_name(fn->name,f->name))return false;
        const auto& suffix=fn->suffixes[0];
        const auto* params=suffix.parameters;
        const auto* guard=RequiresClause(&suffix);
        if(!guard||suffix.qualifiers.size!=2||suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||
           suffix.qualifiers[0].has_operand||suffix.qualifiers[0].noexcept_operand||
           suffix.qualifiers[1].kind!=FunctionQualifierKind::Requires||!params||params!=f->parameters||
           params->has_defaults||params->ellipsis||params->parameters.size!=2)return false;
        const auto* proto=predicate->prototype;
        if(predicate->kind!=EntityKind::ConstraintPredicate||predicate->head!=HeadOf(f)||
           predicate->owner!=f->owner||predicate->parameters!=f->template_parameters||
           predicate->trailing!=guard||predicate->location!=guard->location||predicate->definition||
           predicate->type_constraint_count||predicate->this_type||!proto||proto==f->scope||
           !scalar(predicate->type)||predicate->type->fundamental!=FundamentalType::Bool||
           !checked_type(predicate->type)||
           proto->kind!=ScopeKind::Function||proto->parent!=f->template_parameters||proto->entity||
           predicate->normalization_state==FactState::InProgress)return false;
        const auto* actual=f->scope->bindings;
        const auto* prototype=proto->bindings;
        for(unsigned i=0;i<2;++i) {
            const auto* x=params->parameters[i];
            const auto* type=t->params[i];
            if(!x||x->default_argument||x->explicit_object||x->specifiers.size!=1||
               x->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(x->specifiers[0].name,p->name)||
               !cast_reference_declarator(x->declarator,TokenKind::OP_AMP,false,false)||
               !type||type->kind!=TypeKind::LValueReference||type->cv||!same_type(type->element,p->type))return false;
            const auto* name=x->declarator->name->last().identifier;
            if(!name||!exchange_parameter(f->scope,actual,name,type)||!actual->dependent||
               !exchange_parameter(proto,prototype,name,type))return false;
            actual=actual->next;prototype=prototype->next;
        }
        bool moving=false;
        if(actual||prototype)return false;
        const auto role=exchange_constraints(predicate,p->name,moving)?
            (moving?InertRole::UnionExchange:InertRole::EnumExchange):InertRole::MoveExchange;
        if(!exchange_body(d,f,p,role,predicate))return false;
        return inert_functions_.emplace(f,InertPattern{role,nullptr}).second;
    }

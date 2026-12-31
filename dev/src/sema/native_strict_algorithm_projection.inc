// SPDX-License-Identifier: Apache-2.0
// No arbitrary projection is executed. Check the identity, a forwarding
// call and both member selectors against their dependent return types.
    const ClassEntity* algorithm_callable(const ClassSpecifier* w,unsigned count,bool constructors=false) {
        const auto* owner=constructors?access_.owner:access_.detail;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->final||w->attributes||w->storage||w->pack||
           w->members.size!=count||!plain_name(w->name)||w->name->qualified()||
           !w->bases.empty()||w->has_base_clause)return nullptr;
        const auto* entry=graph_.names.find(owner,w->name->last().identifier);
        const auto* b=entry?entry->tag:nullptr;
        if(!b||!isolated_at(owner,b->ordinal)||entry->type!=b||entry->value||b->introduced_by_using||
           b->kind!=BindingKind::Type||b->dependent||b->hidden||b->invisible||b->declared_in!=owner||
           !b->entity||b->entity->kind!=EntityKind::Class||!binding_identity(b))return nullptr;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        if(c->owner!=owner||c->key!=w->key||c->name!=b->name||c->name!=w->name->last().identifier||
           !c->scope||c->scope->entity!=c||c->scope->kind!=ScopeKind::Class||c->scope->parent!=owner||
           c->scope->directives||c->storage||c->templ||!c->complete||!c->empty||c->anonymous||c->dynamic||
           c->polymorphic||c->dependent_bases||c->members||c->member_count||c->last_member||
           c->user_declared_constructor!=constructors||c->inherits_constructors||c->default_constructor||
           c->copy_constructor||c->move_constructor||c->copy_assignment||c->move_assignment||
           c->implicit_default_constructor||c->has_conversion_functions||c->bases||c->last_base||c->base_count||
           c->pack||c->packed||c->may_alias||c->alignment_request||c->layout!=FactState::NotStarted||
           !checked_type(c->type)||c->type->kind!=TypeKind::Class||ClassOf(c->type)!=c||c->type->cv||
           c->type->target!=target_model::Target::Linux||c->type->transparent_union())return nullptr;
        const auto* dt=c->destructor;
        if(!dt||dt->owner!=c->scope||!dt->implicit||!dt->trivial||dt->deleted||dt->used||
           dt->definition_demanded||dt->demands||dt->demand_node)return nullptr;
        return c;
    }
    bool algorithm_identity(const ClassDecl& d) {
        const auto* w=d.specifier.class_specifier;
        const auto* c=algorithm_callable(w,1);
        if(!c||!w->members[0]||w->members[0]->kind!=DeclKind::Template)return false;
        const auto& t=static_cast<const TemplateDecl&>(*w->members[0]);
        if(!t.declaration||t.declaration->kind!=DeclKind::Function)return false;
        const auto& def=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(def.declared);
        if(!algorithm_method(def,c,true)||!probe_head(t,HeadOf(f),f->template_parameters,c->scope)||
           !f->nothrow||!f->exception_spec||f->parameters->has_defaults||f->type->param_count!=1||
           f->default_arguments||!f->body->body||f->body->body->items.size!=1)return false;
        const auto* p=HeadOf(f)->parameters[0];
        const auto* a=f->parameters->parameters[0];
        const auto* result=f->type->element;
        const auto* b=f->scope->bindings;
        const auto* x=def.declarator;
        if(!b||b->next||!a||a->default_argument||a->explicit_object||a->specifiers.size!=1||
           !view_named(a->specifiers[0],p->name)||!cast_reference_declarator(a->declarator,TokenKind::OP_AMP,false,false)||
           !view_named(def.specifiers[1],p->name)||x->pointers.size!=1||x->pointers[0].kind!=TokenKind::OP_AMP||
           x->pointers[0].alternative||x->pointers[0].class_name||x->pointers[0].atomic||!x->pointers[0].cv.empty()||
           !same_type(f->type->params[0],result)||result->kind!=TypeKind::LValueReference||
           !same_type(result->element,p->type)||!exchange_parameter(f->scope,b,a->declarator->name->last().identifier,result)||
           !iterator_id(inert_return(f->body->body->items[0]),b->name))return false;
        alg_.identity=c;
        ++alg_.next;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool algorithm_method(const FunctionDecl& d,const ClassEntity* c,bool reference=false,
                          bool nested=true,bool trailing=false) {
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* a=d.declarator;
        if(d.attributes||!view_method_type(b,f,a,false,c,nested,true,0,false,trailing)||f->is_static||!f->has_implicit_object()||
           !f->is_operator||f->operator_token!=TokenKind::OP_LPAREN||f->constructor||f->defaulted||f->deleted||
           f->internal_linkage||f->body!=&d.body||!f->definition_ordinal||f->definition_ordinal!=b->ordinal||
           f->definition_location!=d.location+1||d.body.ctor_initializer||b->access!=Access::Public||
           !explicit_abi_supported(f)||f->type->function_cv!=kConst||
           (nested&&(f->templ->definition_type||f->templ->trailing_result!=trailing))||graph_.throw_specification(f)||!f->scope->children||
           f->scope->children->next_sibling||f->scope->children->directives||
           a->name->qualified()||a->name->components.size!=1||a->name->last().kind!=NameComponentKind::Operator||
           a->name->last().op!=f->operator_token||a->name->last().has_arguments||a->name->last().template_keyword||
           a->name->last().alternative||a->pointers.size!=unsigned(reference)||a->c_prototype_star||
           a->c_nested_type_attributes||d.specifiers.size!=2||!search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR))return false;
        return access_.methods.insert(f).second;
    }
    bool algorithm_projection(const TemplateDecl& t) {
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        const auto* h=f?HeadOf(f):nullptr;
        const auto* a=d.declarator;
        const bool choose=alg_.next==AlgorithmDispatch::Choice;
        const unsigned count=alg_.next<=AlgorithmDispatch::Callable?2:3;
        if(!h||!h->ordinal||!f->template_parameters||f->template_parameters->directives||
           t.parameters->parameters.size!=count||!shape_pattern_head(t,h,f->template_parameters,access_.detail,access_.detail)||
           f->owner!=access_.detail||!probe_name(a,d.declared,f->owner,true)||d.attributes||d.specifiers.size!=2||
           !search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR)||!search_word(d.specifiers[1],TokenKind::KW_AUTO)||
           !f->is_constexpr||f->is_consteval||!f->defined||!f->is_inline||!f->inline_member||f->member||f->deleted||
           f->body!=&d.body||d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||!d.body.body||
           d.body.body->items.size!=1||!f->templated||f->instantiated||f->primary||PatternOf(f)||ArgumentsOf(f)||
           f->explicit_instantiation||f->explicit_specialization||f->extern_instantiation||f->is_operator||
           f->constraint_predicate||f->nothrow||f->exception_spec||f->noexcept_pending||f->default_arguments||
           f->contracts||!f->parameters||f->parameters!=a->suffixes[0].parameters||f->parameters->ellipsis||
           f->parameters->has_defaults||!f->scope||f->scope->parent!=f->template_parameters||f->scope->entity!=f||
           f->scope->directives||!f->scope->children||f->scope->children->bindings||f->scope->children->directives||
           !checked_type(f->type)||f->type->kind!=TypeKind::Function||f->type->param_count!=(choose?1u:2u)||
           !f->type->params||f->parameters->parameters.size!=f->type->param_count||f->type->variadic||
           f->definition_location!=d.location+1||f->definition_ordinal!=d.declared->ordinal||!f->definition_ordinal||
           !explicit_abi_supported(f)||!binding_identity(d.declared)||!isolated_at(f->owner,h->ordinal))return false;
        const auto* stmt=d.body.body->items[0];
        if(choose?!algorithm_choice(f,a,stmt):!algorithm_pair(f,a,inert_return(stmt)))return false;
        ++alg_.next;
        ++out_.lookup_identity_checks;
        return access_.methods.insert(f).second;
    }
    bool algorithm_pair(const FunctionEntity* f,const Declarator* a,const Expr* returned) {
        const auto i=alg_.next-AlgorithmDispatch::Callable;
        const auto* h=HeadOf(f);
        const auto& suffix=a->suffixes[0];
        if(i>2||!returned||returned->facts||!f->templ->trailing_result||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::TrailingReturn||
           (i&&f->name!=alg_.project[0]->name)||f->name==alg_.choose->name)return false;
        const Scope* proto=nullptr;
        const auto* decltype_operand=endpoint_decltype(f->type->element,suffix.qualifiers[0].trailing,proto);
        if(!decltype_operand||!proto||proto->parent!=f->template_parameters||proto->directives)return false;
        const Identifier* id[2]={};
        const auto* formal=proto->bindings;
        const auto* actual=f->scope->bindings;
        using K=TokenKind;
        const K qualifiers[]={K::OP_AMP,K::OP_LAND,K::OP_AMP,K::OP_STAR};
        const TypeKind kinds[]={TypeKind::LValueReference,TypeKind::RValueReference,
                                 TypeKind::LValueReference,TypeKind::Pointer};
        for(unsigned j=0;j<2;++j) {
            const auto* p=f->parameters->parameters[j];
            const auto* type=f->type->params[j];
            const auto* source=h->parameters[j?h->count-1:0];
            if(!p||p->default_argument||p->explicit_object||p->specifiers.size!=1||
               !view_named(p->specifiers[0],source->name)||!checked_type(type)||type->cv||
               !same_type(type->element,source->type))return false;
            const auto* x=p->declarator;
            if(!j&&i) {
                if(!x||x->abstract||x->attributes||x->nested||!plain_name(x->name)||x->name->qualified()||
                   x->pack!=PackPosition::None||!x->suffixes.empty()||x->pointers.size!=1||
                   x->c_nested_type_attributes||x->c_prototype_star||x->pointers[0].kind!=K::OP_COLON2||
                   x->pointers[0].alternative||x->pointers[0].atomic||!x->pointers[0].cv.empty()||
                   !expected_param_name(x->pointers[0].class_name,h->parameters[1]->name)||
                   type->kind!=TypeKind::MemberPointer||!same_type(type->owner,h->parameters[1]->type))return false;
            }else if(type->kind!=kinds[(i+1)*j]||
                     !cast_reference_declarator(x,qualifiers[(i+1)*j],false,false))return false;
            id[j]=x->name->last().identifier;
            if(!exchange_parameter(proto,formal,id[j],type)||!exchange_parameter(f->scope,actual,id[j],type)||
               graph_.names.find(f->template_parameters,id[j]))return false;
            formal=formal->next;
            actual=actual->next;
        }
        if(actual||formal||!algorithm_apply_expr(decltype_operand,proto,h,id,i,true)||
           !algorithm_apply_expr(returned,f->scope->children,h,id,i,false))return false;
        alg_.project[i]=f;
        return true;
    }
    bool algorithm_apply_expr(const Expr* e,const Scope* scope,const TemplateHead* h,const Identifier* const* id,unsigned i,bool result) {
        if(i) {
            // The parentheses are part of decltype's reference semantics.
            if(result&&(!e||e->facts||e->kind!=ExprKind::Paren))return false;
            const auto* binary=iterator_binary(result?static_cast<const ParenExpr*>(e)->inner:e,
                                               i==1?TokenKind::OP_DOTSTAR:TokenKind::OP_ARROWSTAR);
            return binary&&iterator_id(binary->left,id[1])&&iterator_id(binary->right,id[0]);
        }
        const auto* call=loan_call(e,1);
        const auto* forward=call?loan_call(call->arguments[0],1):nullptr;
        const auto* n=forward?expected_id(forward->callee):nullptr;
        const auto* owner=loan_.primary?loan_.primary->owner:nullptr;
        if(!forward||!iterator_id(call->callee,id[0])||!iterator_id(forward->arguments[0],id[1])||
           !element_namespace(scope,n,owner,1,1,h->ordinal)||!invoke_component(n->last(),1)||
           !selector_written_type_arg(n->last().arguments[0],h->parameters[1]->name))return false;
        const auto* entry=graph_.names.find(owner,n->last().identifier);
        unsigned seen=0;
        for(auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            const auto* b=node->binding;
            const auto* target=function(b);
            const auto it=inert_functions_.find(target);
            if(!step(n->location)||!target||!b->introduced_by_using||b->declared_in!=owner||
               b->hidden||b->invisible||!same_type(target->type,b->type)||
               b->ordinal>=h->ordinal||target->name!=n->last().identifier||
               it==inert_functions_.end()||it->second.role!=InertRole::Forward)return false;
            const unsigned mask=target->type->params[0]->kind==TypeKind::LValueReference?1:2;
            if(seen&mask)return false;
            seen|=mask;
        }
        return seen==3;
    }

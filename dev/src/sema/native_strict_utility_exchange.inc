// SPDX-License-Identifier: Apache-2.0
// Exact dependent reference-view overload pair and exchange patterns.
// Matching a shape records its primary. It never permits substitution.
    std::unordered_set<const FunctionEntity*> pending_const_views_;
    bool const_view(const FunctionDecl& d,const FunctionEntity* f,const TemplateParameterEntity* p) {
        const auto* t=f->type;
        const auto* fn=d.declarator;
        if(!same_type(t,f->signature)||t->kind!=TypeKind::Function||t->cv||t->function_cv||t->variadic||
           t->target!=target_model::Target::Linux||t->param_count!=1||!t->params||
           !checked_type(t->element)||t->element->kind!=TypeKind::LValueReference||t->element->cv||
           !checked_type(t->element->element)||t->element->element->cv!=kConst||
           !same_type(t->element->element->unqualified,p->type)||!checked_type(t->params[0])||
           t->params[0]->kind!=TypeKind::LValueReference||t->params[0]->cv||!same_type(t->params[0]->element,p->type)||
           d.attributes||d.specifiers.size!=3||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[1].kind!=DeclSpecKind::Keyword||
           d.specifiers[1].keyword!=TokenKind::KW_CONST||d.specifiers[2].kind!=DeclSpecKind::Name||
           !expected_param_name(d.specifiers[2].name,p->name)||
           !cast_reference_declarator(fn,TokenKind::OP_AMP,false,true)||fn->name->last().identifier!=f->name)return false;
        const auto& s=fn->suffixes[0];
        const auto* params=f->parameters;
        if(s.kind!=DeclaratorSuffixKind::Function||s.qualifiers.size!=1||
           s.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||s.qualifiers[0].has_operand||
           s.qualifiers[0].noexcept_operand||!params||params!=s.parameters||params->has_defaults||
           params->ellipsis||params->parameters.size!=1)return false;
        const auto* x=params->parameters[0];
        const auto* b=f->scope->bindings;
        if(!x||x->default_argument||x->explicit_object||x->specifiers.size!=1||
           x->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(x->specifiers[0].name,p->name)||
           !cast_reference_declarator(x->declarator,TokenKind::OP_AMP,false,false)||
           !exchange_parameter(f->scope,b,x->declarator->name->last().identifier,t->params[0])||!b->dependent||b->next)
            return false;
        const auto* block=f->scope->children;
        const auto* body=d.body.body;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->bindings||block->children||
           block->next_sibling||!body||f->body!=&d.body||d.body.try_block||d.body.reserved_call||d.body.ctor_initializer||
           body->function_body_syntax!=kOrdinaryReturn||body->items.size!=1)return false;
        const auto* v=inert_return(body->items[0]);
        return v&&v->kind==ExprKind::Id&&!v->facts&&unqualified_id(v,b->name)&&pending_const_views_.insert(f).second&&
            inert_functions_.emplace(f,InertPattern{InertRole::ConstView,nullptr}).second;
    }
    bool deleted_view(const TemplateDecl& td,const Scope* owner) {
        if(pending_const_views_.empty()||!td.declaration||td.declaration->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*td.declaration);
        if(d.attributes||d.decomposition||d.specifiers.size!=1||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_VOID||d.declarators.size!=1)return false;
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* f=function(b);
        const auto* init=x.initializer;
        if(!init||init->kind!=InitializerKind::Delete||init->expression||!init->arguments.empty()||
           !f||!probe_name(x.declarator,b,owner,true)||f->owner!=owner||f->name!=b->name||
           !f->defined||!f->deleted||f->deletion_diagnostic||f->definition_location||f->scope||f->body||
           !f->templated||f->member||f->is_constexpr||f->is_consteval||f->is_inline||f->is_operator||
           !probe_head(td,HeadOf(f),f->template_parameters,owner)||f->templ->definition_type||f->templ->trailing_result||
           f->instantiated||f->primary||PatternOf(f)||ArgumentsOf(f)||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->instantiation!=FactState::NotStarted||f->unanalyzed_body||f->used||
           f->definition_demanded||f->demand_node||f->demands||f->last_demand||f->constraint_predicate||
           f->nothrow||f->exception_spec||f->noexcept_pending||graph_.throw_specification(f)||f->internal_linkage||
           f->c_linkage||f->default_arguments||!explicit_abi_supported(f))return false;
        const ConstraintPredicate* constraint=nullptr;
        const auto* p=HeadOf(f)->parameters[0];
        const auto* t=f->type;
        const auto& suffix=x.declarator->suffixes[0];
        const auto* params=f->parameters;
        if(!NativeStrictTemplateAudit::constraint(analyzer_,f,constraint)||constraint||
           !same_type(b->type,t)||!same_type(t,f->signature)||t->kind!=TypeKind::Function||t->cv||t->function_cv||
           t->variadic||t->target!=target_model::Target::Linux||t->param_count!=1||!t->params||
           !checked_type(t->element)||!IsVoid(t->element)||!checked_type(t->params[0])||
           t->params[0]->kind!=TypeKind::RValueReference||t->params[0]->cv||!checked_type(t->params[0]->element)||
           t->params[0]->element->cv!=kConst||!same_type(t->params[0]->element->unqualified,p->type)||
           suffix.kind!=DeclaratorSuffixKind::Function||!suffix.qualifiers.empty()||!params||
           params!=suffix.parameters||params->has_defaults||params->ellipsis||params->parameters.size!=1)return false;
        const auto* arg=params->parameters[0];
        if(!arg||arg->default_argument||arg->explicit_object||arg->specifiers.size!=2||
           arg->specifiers[0].kind!=DeclSpecKind::Keyword||arg->specifiers[0].keyword!=TokenKind::KW_CONST||
           arg->specifiers[1].kind!=DeclSpecKind::Name||!expected_param_name(arg->specifiers[1].name,p->name))return false;
        const auto* q=arg->declarator;
        if(!q||q->name||q->abstract||q->nested||q->attributes||q->pack!=PackPosition::None||
           q->c_prototype_star||q->c_nested_type_attributes||q->pointers.size!=1||!q->suffixes.empty())return false;
        const auto& ptr=q->pointers[0];
        const auto* entry=graph_.names.find(owner,f->name);
        const auto* list=entry?entry->functions:nullptr;
        if(ptr.kind!=TokenKind::OP_LAND||ptr.alternative||ptr.class_name||!ptr.cv.empty()||ptr.atomic||
           !list||!list->next||list->next->next||entry->type||entry->tag)return false;
        const auto* view=list->binding==b?list->next->binding:list->next->binding==b?list->binding:nullptr;
        if(!view||view->ordinal>=b->ordinal||view->introduced_by_using||view->declared_in!=owner||
           !pending_const_views_.erase(function(view)))return false;
        ++out_.lookup_identity_checks;
        return inert_functions_.emplace(f,InertPattern{InertRole::DeletedView,nullptr}).second;
    }
    // Only a previously proved, fixed-arity import can be excluded
    // from a qualified overload set. Unknowns, defaults and packs may
    // change viability. Never discard one on a speculative conversion.
    bool fixed_import_excess(const FunctionEntity* f,unsigned count) {
        const auto* params=f?f->parameters:nullptr;
        const auto* head=f?HeadOf(f):nullptr;
        if(!f||!head||!params||!f->type||f->type->kind!=TypeKind::Function||
           (!range_.selected(f)&&!inert_functions_.contains(f))||f->member||f->instantiated||
           f->default_arguments||f->type->variadic||params->ellipsis||params->has_defaults||
           f->type->param_count!=params->parameters.size||params->parameters.size<=count||
           head->trailing_pack!=head->count)return false;
        for(const auto* p:params->parameters)
            if(!p||!step(p->location)||p->default_argument||p->explicit_object||!p->declarator||
               p->declarator->nested||p->declarator->pack!=PackPosition::None)return false;
        return true;
    }
    // Resolve the unique imported move overload, retaining its actual
    // owner for the cv guard and, when present, the forwarding pair.
    const FunctionEntity* imported_move(const Expr* callee,const Scope* owner,const Scope* block,uint32_t limit) {
        if(!callee||callee->kind!=ExprKind::Id||callee->facts||callee->adl_only)return nullptr;
        const auto* n=expected_id(callee);
        if(!plain_name(n)||!element_namespace(block,n,owner,1,1,limit))return nullptr;
        const auto* entry=graph_.names.find(owner,n->last().identifier);
        const auto* list=entry?entry->functions:nullptr;
        const Binding* b=nullptr;
        for(auto* node=list;node;node=node->next) {
            const auto* row=node->binding;
            if(!step(n->location)||!row||!row->introduced_by_using||row->declared_in!=owner||
               !row->ordinal||row->ordinal>graph_.bindings||row->hidden||row->invisible)return nullptr;
            const auto* fn=function(row);
            if(!fn||fn->name!=n->last().identifier||!same_type(fn->type,row->type))return nullptr;
            if(row->ordinal>limit||fixed_import_excess(fn,1))continue;
            if(b)return nullptr;
            b=row;
        }
        if(!b)return nullptr;
        const auto* f=function(b);
        const auto it=inert_functions_.find(f);
        return f&&f->name==n->last().identifier&&same_type(f->type,b->type)&&f->owner!=owner&&
            it!=inert_functions_.end()&&it->second.role==InertRole::RemoveReference?f:nullptr;
    }
    bool move_exchange_constraints(const ConstraintPredicate* pred,const Identifier* type,const Scope* owner,uint32_t limit) {
        const Expr* terms[4]={};
        const auto* expr=bare(pred->trailing);
        for(unsigned i=4;i-->0;) {
            const auto* op=expected_binary(expr,TokenKind::OP_LAND);
            if(!op||!step(op->location)||!op->right)return false;
            terms[i]=op->right;expr=op->left;
        }
        const auto* either=expected_binary(bare(expr),TokenKind::OP_LOR);
        if(!either||!exchange_trait(either->left,type,GnuTrait::IsIntegral)||
           !exchange_trait(either->right,type,GnuTrait::IsClass)||
           !exchange_trait(terms[1],type,GnuTrait::IsNothrowConstructible)||
           !exchange_trait(terms[2],type,GnuTrait::IsNothrowAssignable)||
           !exchange_trait(terms[3],type,GnuTrait::IsNothrowDestructible))return false;
        const auto* n=expected_id(terms[0]);
        if(!n||n->components.size!=4||!element_namespace(pred->prototype,n,owner,2,2,limit)||
           n->last().kind!=NameComponentKind::Identifier||n->last().has_arguments||n->last().template_keyword)return false;
        const auto& id=n->components[2];
        if(id.kind!=NameComponentKind::Identifier||id.template_keyword||!id.has_arguments||id.arguments.size!=2||
           !selector_written_type_arg(id.arguments[0],type)||!id.arguments[1].type||id.arguments[1].expression||
           id.arguments[1].pack)return false;
        const auto* entry=graph_.names.find(owner,id.identifier);
        const auto* b=entry?entry->type:nullptr;
        if(!b||b!=entry->tag||entry->value||!IsClassTemplate(b)||b->introduced_by_using||b->declared_in!=owner)return false;
        const auto* same=static_cast<const ClassEntity*>(b->entity);
        const auto it=same_type_patterns_.find(same);
        const auto* alias=transform_name(id.arguments[1].type);
        if(it==same_type_patterns_.end()||!it->second.partial||n->last().identifier!=predicate_value_name(same)||
           !element_namespace(pred->prototype,alias,owner,2,1,limit)||alias->last().kind!=NameComponentKind::Identifier||
           alias->last().template_keyword||!alias->last().has_arguments||alias->last().arguments.size!=1||
           !selector_written_type_arg(alias->last().arguments[0],type))return false;
        const auto* a=graph_.names.find(owner,alias->last().identifier);
        const auto* cv=a?a->type:nullptr;
        const auto t=transform_forward_aliases_.find(cv);
        if(!cv||cv->introduced_by_using||a->value||cv->declared_in!=owner||t==transform_forward_aliases_.end())return false;
        const auto c=cv_compositions_.find(t->second);
        return c!=cv_compositions_.end()&&!c->second.ref_first;
    }
    bool exchange_qualification(const FunctionEntity* f,const DeclaratorSuffix& suffix,const Identifier* first,
                                const Identifier* second) {
        const auto& spec=suffix.qualifiers[0];
        const auto* expr=spec.noexcept_operand;
        const auto* both=expected_binary(expr,TokenKind::OP_LAND);
        return spec.has_operand&&both&&NativeStrictTemplateAudit::pending_exception(analyzer_,f,expr)&&
            exchange_trait(both->left,first,GnuTrait::IsNothrowConstructible)&&
            exchange_trait(both->right,first,GnuTrait::IsNothrowAssignable,second);
    }
    bool direct_exchange(const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h) {
        const bool replace=h->count==2;
        const auto* p=h->parameters[0];
        const auto* t=f->type;
        const auto* fn=d.declarator;
        if(!same_type(t,f->signature)||t->kind!=TypeKind::Function||t->cv||t->function_cv||t->variadic||
           t->target!=target_model::Target::Linux||t->param_count!=2||!t->params||d.attributes||
           d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||!probe_name(fn,d.declared,f->owner,true))return false;
        const auto& result=d.specifiers[1];
        const auto& suffix=fn->suffixes[0];
        const auto* params=suffix.parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||!params||params!=f->parameters||
           params->has_defaults||params->ellipsis||params->parameters.size!=2)return false;
        if(replace) {
            if(!same_type(t->element,p->type)||result.kind!=DeclSpecKind::Name||!expected_param_name(result.name,p->name)||
               !exchange_qualification(f,suffix,p->name,h->parameters[1]->name))return false;
        }else if(!checked_type(t->element)||!IsVoid(t->element)||result.kind!=DeclSpecKind::Keyword||
                 result.keyword!=TokenKind::KW_VOID||suffix.qualifiers[0].has_operand||suffix.qualifiers[0].noexcept_operand)
            return false;
        auto* b=f->scope->bindings;
        for(unsigned i=0;i<2;++i) {
            const auto* param=h->parameters[replace?i:0];
            const auto* a=params->parameters[i];
            const auto* type=t->params[i];
            if(!a||a->default_argument||a->explicit_object||a->specifiers.size!=1||
               a->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(a->specifiers[0].name,param->name)||
               !checked_type(type)||type->cv||!checked_type(type->element))return false;
            const auto* arg=a->declarator;
            if(replace) {
                if(!cast_reference_declarator(arg,i?TokenKind::OP_LAND:TokenKind::OP_AMP,false,false)||
                   type->kind!=(i?TypeKind::RValueReference:TypeKind::LValueReference)||
                   !same_type(type->element,param->type))return false;
            }else {
                if(!arg||arg->abstract||arg->nested||arg->attributes||arg->pack!=PackPosition::None||
                   !plain_name(arg->name)||arg->name->qualified()||arg->pointers.size!=2||!arg->suffixes.empty()||
                   type->kind!=TypeKind::LValueReference||type->element->kind!=TypeKind::Pointer||
                   type->element->cv||!same_type(type->element->element,p->type))return false;
                for(unsigned j=0;j<2;++j) {
                    const auto& op=arg->pointers[j];
                    if(op.kind!=(j?TokenKind::OP_AMP:TokenKind::OP_STAR)||op.alternative||op.atomic||
                       op.class_name||!op.cv.empty())return false;
                }
            }
            if(!exchange_parameter(f->scope,b,arg->name->last().identifier,type)||!b->dependent)return false;
            b=b->next;
        }
        const auto role=replace?InertRole::ReplaceExchange:InertRole::PointerExchange;
        return !b&&exchange_body(d,f,p,role)&&inert_functions_.emplace(f,InertPattern{role,nullptr}).second;
    }

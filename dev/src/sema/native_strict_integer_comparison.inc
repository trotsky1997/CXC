// SPDX-License-Identifier: Apache-2.0
// A dependent integer comparison family. Inertness does not establish
// the result of any comparison or the safety of any conversion.
    struct Comparison {
        enum Step { Less,Greater,AtMost,AtLeast,Equal,Different,Range,Done };
        Step next=Less;
        const Scope* owner=nullptr;
        const ConceptEntity* constraint=nullptr;
        const FunctionEntity *less=nullptr,*greater=nullptr,*equal=nullptr;
        const VariableEntity *integral=nullptr,*same=nullptr,*sign=nullptr;
        const AliasTemplateEntity *cv=nullptr,*counterpart=nullptr;
        const Type *first=nullptr,*second=nullptr,*plain=nullptr;
        const ClassEntity *limits=nullptr,*conversion=nullptr;
        unsigned seen=0;
    } comparison_;
    struct Compared {
        const Scope* block;
        const TemplateHead* head;
        const Identifier* left=nullptr;
        const Identifier* right=nullptr;
    };
    const Binding* comparison_binding(const Name* n,const Scope* scope,bool value,unsigned count) {
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1)return nullptr;
        const auto& id=n->last();
        if(!id.identifier||id.kind!=NameComponentKind::Identifier||id.template_keyword||!id.has_arguments||
           id.expanded||id.arguments.size!=count||!element_lookup(scope,comparison_.owner,id.identifier,n->location))
            return nullptr;
        const auto* e=graph_.names.find(comparison_.owner,id.identifier);
        const auto* b=e?(value?e->value:e->type):nullptr;
        if(!b||!b->entity||b->declared_in!=comparison_.owner||b->name!=id.identifier||b->invisible||
           (b->hidden&&b->entity->kind!=EntityKind::AliasTemplate)||
           (value?e->type:e->value)||b->entity->name!=b->name)return nullptr;
        return b;
    }
    // Resolve the checked forwarding variable to its checked class predicate.
    const VariableEntity* comparison_trait(const Name* n,const Scope* scope,GnuTrait kind,bool equality) {
        const auto* b=comparison_binding(n,scope,true,equality?2:1);
        return forwarding_trait(b,kind,equality);
    }
    const VariableEntity* forwarding_trait(const Binding* b,GnuTrait kind,bool equality) {
        if(!b||b->introduced_by_using||b->kind!=BindingKind::Variable||b->entity->kind!=EntityKind::Variable)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!inert_shape_values_.contains(v)||!v->templ||!v->templ->initializer)return nullptr;
        const auto* id=expected_id(v->templ->initializer->expression);
        if(!id||id->components.size!=2)return nullptr;
        const auto* e=graph_.names.find(v->owner,id->components[0].identifier);
        const auto* tag=e?e->type:nullptr;
        if(!tag||!IsClassTemplate(tag)||!tag->entity||tag->entity->kind!=EntityKind::Class)return nullptr;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        if(equality) {
            const auto it=same_type_patterns_.find(c);
            return it!=same_type_patterns_.end()&&it->second.partial?v:nullptr;
        }
        if(!inert_shape_predicates_.contains(c))return nullptr;
        const auto* w=c->templ->definition;
        if(!w||w->bases.size!=1||!w->bases[0].name)return nullptr;
        const auto& args=w->bases[0].name->last().arguments;
        const auto* tr=args.size==1?args[0].expression:nullptr;
        return tr&&tr->kind==ExprKind::BuiltinTrait&&static_cast<const BuiltinTraitExpr*>(tr)->trait==kind?v:nullptr;
    }
    bool comparison_cv(const TemplateArgument& a,const Scope* scope,const TemplateParameterEntity* p) {
        if(a.pack||a.expression||!a.type)return false;
        const auto* n=transform_name(a.type);
        const auto* b=comparison_binding(n,scope,false,1);
        if(!b||b->kind!=BindingKind::TypeAlias||b->entity->kind!=EntityKind::AliasTemplate||
           !selector_written_type_arg(n->last().arguments[0],p->name))return false;
        if(b->introduced_by_using)b=shape_import(b);
        const auto it=transform_forward_aliases_.find(b);
        if(it==transform_forward_aliases_.end())return false;
        const auto cv=cv_compositions_.find(it->second);
        if(cv==cv_compositions_.end()||cv->second.ref_first)return false;
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        if(comparison_.cv&&comparison_.cv!=alias)return false;
        comparison_.cv=alias;
        const auto* ty=NativeStrictTemplateAudit::existing_alias(analyzer_,alias,p->type);
        if(!checked_type(ty)||ty->kind!=TypeKind::TemplateParameter||ty->cv||
           (comparison_.plain&&!same_type(ty,comparison_.plain)))return false;
        comparison_.plain=ty->canonical;
        return true;
    }
    bool comparison_concept(const ConceptEntity* c) {
        const auto* h=c->head;
        if(c->normalization_state!=FactState::NotStarted||c->normalized||c->type_constraint_count||c->trailing||
           !c->definition||!h||h->count!=1||h->trailing_pack!=1||!h->parameters||!h->parameters[0]||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h)||!c->parameters||c->parameters->parent!=c->owner||
           c->owner->directives||c->parameters->directives)return false;
        const auto* p=h->parameters[0];
        if(!p->name||p->owner!=c->parameters||p->non_type||p->pack||p->template_template||!checked_type(p->type)||
           !same_type(p->type,comparison_.first))return false;
        const auto* expr=c->definition;
        const TokenKind excluded[]={TokenKind::KW_BOOL,TokenKind::KW_CHAR,TokenKind::KW_WCHAR_T,
                                    TokenKind::KW_CHAR8_T,TokenKind::KW_CHAR16_T,TokenKind::KW_CHAR32_T};
        for(unsigned i=6;i--;) {
            const auto* both=expected_binary(expr,TokenKind::OP_LAND);
            if(!both||both->facts)return false;
            const auto* n=expected_id(record_negated(both->right));
            const auto* same=comparison_trait(n,p->owner,GnuTrait::IsIntegral,true);
            if(!same||(comparison_.same&&comparison_.same!=same))return false;
            const auto& args=n->last().arguments;
            const auto& a=args[1];
            if(!comparison_cv(args[0],p->owner,p)||a.pack||a.expression||!a.type||
               !selector_empty_declarator(a.type->declarator)||a.type->specifiers.size!=1||
               a.type->specifiers[0].kind!=DeclSpecKind::Keyword||a.type->specifiers[0].keyword!=excluded[i])return false;
            comparison_.same=same;
            expr=both->left;
        }
        const auto* n=expected_id(expr);
        comparison_.integral=comparison_trait(n,p->owner,GnuTrait::IsIntegral,false);
        return comparison_.integral&&selector_written_type_arg(n->last().arguments[0],p->name);
    }
    bool comparison_head(const TemplateDecl& t,const FunctionEntity* f,const TemplateHead* h) {
        const ConstraintPredicate* pred=nullptr;
        if(!NativeStrictTemplateAudit::constraint(analyzer_,f,pred)||!pred||pred->head!=h||
           pred->parameters!=f->template_parameters||pred->definition||pred->trailing||pred->prototype||
           pred->this_type||pred->normalized||pred->normalization_state!=FactState::NotStarted||
           pred->type_constraint_count!=2||!pred->type_constraints||f->template_parameters->directives||
           !isolated_at(f->owner,f->definition_ordinal)||f->is_operator||f->default_arguments||!f->nothrow||!f->exception_spec||
           f->noexcept_pending||comparison_.next==Comparison::Done)return false;
        for(unsigned i=0;i<2;++i) {
            const auto* w=t.parameters->parameters[i];
            const auto* p=h->parameters[i];
            const auto* n=pred->type_constraints[i].name;
            if(!w||w->kind!=TemplateParameterKind::ConstrainedType||w->specifiers.size!=1||w->default_type||
               w->specifiers[0].kind!=DeclSpecKind::Name||w->specifiers[0].name!=n||w->pack||!w->name||
               w->default_value||w->declarator||w->parameters||pred->type_constraints[i].index!=i||
               !p||p->owner!=f->template_parameters||p->name!=w->name||p->index!=i||p->non_type||p->pack||
               p->template_template||!p->canonical||p->canonical->canonical!=p->canonical||
               !checked_type(p->type)||p->type->kind!=TypeKind::TemplateParameter||p->type->cv||
               !same_type(p->type,p->canonical->type)||(h->defaults&&h->defaults[i])||
               (h->default_values&&h->default_values[i]))return false;
            const auto* e=graph_.names.find(p->owner,p->name);
            if(!e||!e->type||e->type->entity!=p||e->type->declared_in!=p->owner||
               !same_type(e->type->type,p->type)||!plain_name(n)||n->global||n->components.size!=2||
               graph_.names.find(p->owner,n->components[0].identifier))return false;
            const auto* scope=direct_child_namespace(f->owner,n->components[0]);
            const auto* entry=scope?graph_.names.find(scope,n->last().identifier):nullptr;
            const auto* b=entry?entry->value:nullptr;
            if(!b||b->kind!=BindingKind::Concept||entry->type||!b->entity||b->entity->kind!=EntityKind::Concept||
               b->introduced_by_using||b->declared_in!=scope||b->entity->owner!=scope||
               b->entity->name!=n->last().identifier||b->hidden||b->invisible)return false;
            if(!comparison_.constraint) {
                comparison_.owner=f->owner;
                comparison_.first=p->type->canonical;
                comparison_.constraint=static_cast<const ConceptEntity*>(b->entity);
                if(!comparison_concept(comparison_.constraint))return false;
            }
            if(b->entity!=comparison_.constraint||f->owner!=comparison_.owner)return false;
            if(i&&!comparison_.second)comparison_.second=p->type->canonical;
            if(p->type->canonical!=(i?comparison_.second:comparison_.first))return false;
        }
        return true;
    }
    bool comparison_signature(const FunctionDecl& d,const FunctionEntity* f,Compared& op) {
        const auto* type=f->type;
        const auto* e=graph_.names.find(f->owner,f->name);
        const auto* block=op.block;
        if(!e||!e->functions||e->functions->next||e->functions->binding!=d.declared||e->type||
           !block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->directives||block->next_sibling||
           !step(d.location)||!checked_type(type)||type->kind!=TypeKind::Function||type->variadic||
           type->function_cv||!same_type(type,f->signature)||!scalar(type->element)||type->element->cv||
           type->element->fundamental!=FundamentalType::Bool||d.attributes||
           d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[1].kind!=DeclSpecKind::Keyword||
           d.specifiers[1].keyword!=TokenKind::KW_BOOL||!probe_name(d.declarator,d.declared,f->owner,true)||
           f->body!=&d.body||d.body.try_block||d.body.reserved_call||d.body.ctor_initializer||!d.body.body)return false;
        const bool range=comparison_.next==Comparison::Range;
        const auto& suffix=d.declarator->suffixes[0];
        const auto* params=f->parameters;
        if(type->param_count!=(range?1u:2u)||!type->params||!params||suffix.parameters!=params||
           params->parameters.size!=type->param_count||params->has_defaults||params->ellipsis||
           suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand||
           suffix.qualifiers[0].noexcept_operand||d.body.body->items.size!=(range?2u:1u)||
           (!range&&block->bindings)||(comparison_.next!=Comparison::Less&&block->children))return false;
        auto* b=f->scope->bindings;
        for(unsigned i=0;i<type->param_count;++i) {
            const auto* p=op.head->parameters[i+unsigned(range)];
            const auto* a=params->parameters[i];
            if(!a||a->default_argument||a->explicit_object||a->specifiers.size!=1||
               a->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(a->specifiers[0].name,p->name)||
               !same_type(type->params[i],p->type)||!probe_name(a->declarator,b,f->scope,false)||
               !exchange_parameter(f->scope,b,b->name,p->type)||!b->dependent)return false;
            if(i)op.right=b->name;
            else op.left=b->name;
            b=b->next;
        }
        return !b;
    }
    bool comparison_sign(const Compared& op,const Expr* expr,unsigned i) {
        const auto* n=expected_id(expr);
        const auto* v=comparison_trait(n,op.block,GnuTrait::IsSigned,false);
        if(!v||(comparison_.sign&&comparison_.sign!=v)||
           !selector_written_type_arg(n->last().arguments[0],op.head->parameters[i]->name))return false;
        comparison_.sign=v;
        return true;
    }
    bool comparison_cast(const Compared& op,const Expr* expr,unsigned i) {
        const auto* cast=integral_cast(expr);
        if(!cast||!integral_id(cast->operand,i?op.right:op.left))return false;
        const auto* n=transform_name(cast->type);
        const auto* b=comparison_binding(n,op.block,false,1);
        const auto* p=op.head->parameters[i];
        if(!b||b->introduced_by_using||b->kind!=BindingKind::TypeAlias||b->entity->kind!=EntityKind::AliasTemplate||
           !selector_written_type_arg(n->last().arguments[0],p->name))return false;
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        if(!alias->head||alias->head->alias_requests!=2||
           (comparison_.counterpart&&comparison_.counterpart!=alias))return false;
        comparison_.counterpart=alias;
        const auto* t=NativeStrictTemplateAudit::existing_alias(analyzer_,alias,p->type);
        if(!checked_type(t)||t->kind!=TypeKind::TemplateParameter||!t->entity||
           t->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* member=static_cast<const TemplateParameterEntity*>(t->entity);
        const auto* q=sequence_qualified(t,member->name);
        const auto* c=checked_type(q)?ClassOf(q):nullptr;
        const auto* f=c?c->templ:nullptr;
        const auto it=integer_wrappers_.find(f?f->pattern:nullptr);
        if(it==integer_wrappers_.end()||it->second!=member->name||!f->dependent||
           f->argument_count!=1||!f->arguments||f->arguments[0]!=p->type->canonical||f->dependent_repeats||
           (i&&f->specialization_location))return false;
        if(i)comparison_.conversion=c;
        return true;
    }
    static const IfStmt* comparison_branch(const Stmt* s) {
        if(!s||s->kind!=StmtKind::If)return nullptr;
        const auto* b=static_cast<const IfStmt*>(s);
        return b->is_constexpr&&!b->constexpr_value&&b->consteval_kind==IfStmt::Consteval::None&&
            !b->condition.declaration&&b->condition.expression&&b->then_branch&&b->else_branch?b:nullptr;
    }
    bool comparison_less(const Compared& op,const Stmt* s) {
        const auto* first=comparison_branch(s);
        const auto* next=comparison_branch(first?first->else_branch:nullptr);
        if(!next||!step(next->location))return false;
        const auto* test=expected_binary(first->condition.expression,TokenKind::OP_EQ);
        const auto* simple=expected_binary(inert_return(first->then_branch),TokenKind::OP_LT);
        if(!test||!comparison_sign(op,test->left,0)||!comparison_sign(op,test->right,1)||
           !simple||!integral_id(simple->left,op.left)||!integral_id(simple->right,op.right)||
           !comparison_sign(op,next->condition.expression,0))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* terms=expected_binary(inert_return(i?next->else_branch:next->then_branch),
                i?TokenKind::OP_LAND:TokenKind::OP_LOR);
            if(!terms||!sequence_compare(terms->left,i?op.right:op.left,i?TokenKind::OP_GE:TokenKind::OP_LT,"0"))return false;
            const auto* lt=expected_binary(terms->right,TokenKind::OP_LT);
            if(!lt||!integral_id(i?lt->left:lt->right,i?op.left:op.right)||
               !comparison_cast(op,i?lt->right:lt->left,i))return false;
        }
        return true;
    }
    const CallExpr* comparison_call(const Compared& op,const Expr* e,const FunctionEntity* target) {
        if(!target||!e||e->kind!=ExprKind::Call||e->facts)return nullptr;
        const auto* call=static_cast<const CallExpr*>(e);
        const auto* n=expected_id(call->callee);
        if(!plain_name(n)||!element_namespace(op.block,n,target->owner,1,1,op.head->ordinal)||n->last().identifier!=target->name||
           call->callee->kind!=ExprKind::Id||call->callee->facts||call->callee->adl_only||
           call->arguments.size!=2)return nullptr;
        // The earlier declaration was proved to be the sole overload.
        return inert_functions_.contains(target)?call:nullptr;
    }
    bool comparison_forward(const Compared& op,const Expr* e,bool equal,bool reverse) {
        const auto* call=comparison_call(op,e,equal?comparison_.equal:comparison_.less);
        return call&&integral_id(call->arguments[0],reverse?op.right:op.left)&&
            integral_id(call->arguments[1],reverse?op.left:op.right);
    }
    // Check both named methods for every allowed fundamental rank. A
    // forwarding method such as lowest() is not a second boundary.
    bool comparison_extreme(const FunctionEntity* method,const Type* type,bool high) {
        const auto* ret=bare(inert_return(method->body->body->items[0]));
        if(!ret||ret->kind!=ExprKind::Cast||type->target!=target_model::Target::Linux)return false;
        const auto* operand=bare(static_cast<const CastExpr*>(ret)->operand);
        if(!numeric_bound(operand))return false;
        const bool sign=type->fundamental<=FundamentalType::LongLongInt;
        const unsigned bits=8u*FundamentalTypeSize(type->fundamental,type->target);
        if(!bits||bits>64)return false;
        const uint64_t largest=UINT64_MAX>>(64u-bits+unsigned(sign));
        if(high||!sign)return numeric_literal(operand)&&operand->facts->value==(high?largest:0u);
        const auto* sub=expected_binary(operand,TokenKind::OP_MINUS);
        const auto* neg=sub?bare(sub->left):nullptr;
        return neg&&neg->kind==ExprKind::Unary&&bare(static_cast<const UnaryExpr*>(neg)->operand)->facts->value==largest;
    }
    bool comparison_bounds(const Identifier* low,const Identifier* high,const ClassEntity* primary) {
        unsigned seen=0;
        for(const auto* c:numeric_specializations_) {
            if(!step(UINT32_MAX))return false;
            const auto* f=c->templ;
            if(!f||f->pattern!=primary)continue;
            const auto* t=f->arguments[0];
            if(!checked_type(t)||t->kind!=TypeKind::Fundamental||t->cv)return false;
            if(t->fundamental>FundamentalType::UnsignedLongLongInt)continue;
            const auto* first=graph_.names.find(c->scope,low);
            const auto* last=graph_.names.find(c->scope,high);
            const auto* a=function(first?first->value:nullptr);
            const auto* b=function(last?last->value:nullptr);
            if(!a||!b||!numeric_methods_.contains(a)||!numeric_methods_.contains(b)||
               a->owner!=c->scope||b->owner!=c->scope||first->value->ordinal>=last->value->ordinal||
               !same_type(a->type->element,t)||!same_type(b->type->element,t)||
               !comparison_extreme(a,t,false)||!comparison_extreme(b,t,true))return false;
            seen|=1u<<unsigned(t->fundamental);
        }
        return seen==1023;
    }
    bool comparison_range(const Compared& op,const Stmt* s,const Expr* e) {
        const auto* both=expected_binary(e,TokenKind::OP_LAND);
        if(!both||!s||s->kind!=StmtKind::Declaration)return false;
        const auto* d=static_cast<const DeclarationStmt*>(s)->declaration;
        if(!d||d->kind!=DeclKind::Alias)return false;
        const auto& alias=static_cast<const AliasDecl&>(*d);
        const auto* decl=op.block->bindings;
        if(!decl||decl->next||alias.attributes||!alias.name||alias.declared!=decl||decl->name!=alias.name||
           decl->kind!=BindingKind::TypeAlias||decl->declared_in!=op.block||decl->aligned_alias||
           !checked_type(decl->type)||!decl->entity||decl->entity->kind!=EntityKind::Typedef||
           !same_type(decl->type,decl->entity->type))return false;
        const auto* name=transform_name(alias.type);
        const auto* b=comparison_binding(name,op.block,false,1);
        const auto* c=ClassOf(decl->type);
        const auto* f=c?c->templ:nullptr;
        if(!b||!IsClassTemplate(b)||b->introduced_by_using||!f||!f->pattern||f->pattern!=b->entity||
           !numeric_primaries_.contains(f->pattern)||!comparison_cv(name->last().arguments[0],op.block,op.head->parameters[0])||
           f->argument_count!=1||!f->arguments||f->arguments[0]!=comparison_.plain||!f->dependent||
           f->role!=TemplateRole::Specialization||f->specialization_location!=name->last().location||
           f->dependent_repeats||f->definition||f->definition_state!=FactState::NotStarted||f->partial||
           f->definition_parameters||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           f->alias_stand_in||c->complete||c->scope||c->members||c->layout!=FactState::NotStarted)return false;
        const Identifier* limits[2]={};
        for(unsigned i=0;i<2;++i) {
            const auto* call=comparison_call(op,record_negated(i?both->right:both->left),
                                             i?comparison_.greater:comparison_.less);
            if(!call||!integral_id(call->arguments[0],op.left))return false;
            const auto* arg=call->arguments[1];
            if(!arg||arg->kind!=ExprKind::Call||arg->facts)return false;
            const auto* invoke=static_cast<const CallExpr*>(arg);
            const auto* n=expected_id(invoke->callee);
            if(!invoke->arguments.empty()||!n||n->global||n->typename_keyword||n->components.size!=2||
               invoke->callee->facts||invoke->callee->adl_only||n->components[0].identifier!=alias.name)return false;
            for(const auto& part:n->components)
                if(!part.identifier||part.kind!=NameComponentKind::Identifier||part.template_keyword||part.has_arguments)return false;
            limits[i]=n->last().identifier;
        }
        comparison_.limits=c;
        return comparison_bounds(limits[0],limits[1],f->pattern);
    }
    bool comparison_function(const TemplateDecl& td,const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h) {
        if(!comparison_head(td,f,h))return false;
        Compared op{f->scope->children,h};
        if(!comparison_signature(d,f,op))return false;
        const auto& items=d.body.body->items;
        const auto* value=inert_return(items[0]);
        switch(comparison_.next) {
        case Comparison::Less:
            if(!comparison_less(op,items[0]))return false;
            comparison_.less=f;
            break;
        case Comparison::Greater:
            if(!comparison_forward(op,value,false,true))return false;
            comparison_.greater=f;
            break;
        case Comparison::AtMost:
        case Comparison::AtLeast:
            if(!comparison_forward(op,record_negated(value),false,comparison_.next==Comparison::AtMost))return false;
            break;
        case Comparison::Equal: {
            const auto* and_op=expected_binary(value,TokenKind::OP_LAND);
            if(!and_op||!comparison_forward(op,record_negated(and_op->left),false,false)||
               !comparison_forward(op,record_negated(and_op->right),false,true))return false;
            comparison_.equal=f;
            break;
        }
        case Comparison::Different:
            if(!comparison_forward(op,record_negated(value),true,false))return false;
            break;
        case Comparison::Range:
            if(!comparison_range(op,items[0],inert_return(items[1])))return false;
            break;
        case Comparison::Done:return false;
        }
        if(!inert_functions_.emplace(f,InertPattern{InertRole::Comparison,nullptr}).second)return false;
        comparison_.next=static_cast<Comparison::Step>(comparison_.next+1);
        ++out_.lookup_identity_checks;
        return true;
    }
    // A conditional variable template-id has a cache entry even before
    // its initializer or value is selected. Count canonical hits as well.
    bool dormant_variable(const SpecializationKey& key,const Entity* entity,unsigned arity) {
        if(!entity||entity->kind!=EntityKind::Variable)return false;
        const auto* v=static_cast<const VariableEntity*>(entity);
        const auto* f=v->templ;
        if(!f||f->pattern!=key.primary||!inert_shape_values_.contains(f->pattern)||
           key.count!=arity||!key.arguments||f->arguments!=key.arguments||f->argument_count!=key.count||
           v->defined||!v->is_constexpr||v->constant!=ConstantState::Unknown||f->explicit_definition||
           f->initializer||f->bound||f->parameters||f->scope||f->head||f->demanded||f->auto_type||
           f->state!=FactState::NotStarted||f->partials||f->partial_positions||f->next_partial||!f->binding||
           !f->binding->hidden||f->binding->entity!=v||f->binding->declared_in!=v->owner||
           !same_type(f->binding->type,v->type)||!same_type(v->type,key.primary->type)||
           v->name!=key.primary->name||v->owner!=key.primary->owner)return false;
        return true;
    }
    bool comparison_variable(const SpecializationKey& key,const Entity* entity) {
        const bool same=key.primary==comparison_.same;
        if(comparison_.next!=Comparison::Done||!dormant_variable(key,entity,same?2u:1u))return false;
        const auto* f=static_cast<const VariableEntity*>(entity)->templ;
        unsigned bit=0;
        const auto* first=key.arguments[0];
        if(same&&first==comparison_.plain) {
            const auto* second=key.arguments[1];
            if(!checked_type(second)||second->kind!=TypeKind::Fundamental||second->cv)return false;
            using F=FundamentalType;
            const F excluded[]={F::Bool,F::Char,F::WcharT,F::Char8T,F::Char16T,F::Char32T};
            for(unsigned i=0;i<6;++i)if(second->fundamental==excluded[i])bit=1u<<i;
        }else if(key.primary==comparison_.integral&&first==comparison_.first)bit=64;
        else if(key.primary==comparison_.sign&&first==comparison_.first)bit=128;
        else if(key.primary==comparison_.sign&&first==comparison_.second)bit=256;
        if(!bit||(comparison_.seen&bit)||f->specialization_repeats!=(bit==128?1u:0u))return false;
        comparison_.seen|=bit;
        return true;
    }
    bool comparison_limits(const SpecializationKey& key,const Entity* entity) {
        if(!entity||comparison_.next!=Comparison::Done||entity!=comparison_.limits||(comparison_.seen&512u)||
           key.primary!=comparison_.limits->templ->pattern||key.arguments!=comparison_.limits->templ->arguments||
           key.count!=1||!key.arguments||key.arguments[0]!=comparison_.plain)return false;
        comparison_.seen|=512;
        return true;
    }

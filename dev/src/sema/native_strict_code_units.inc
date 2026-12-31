// SPDX-License-Identifier: Apache-2.0
// Declaration-only character policy family. A narrow specialization
// inherits already checked byte services. The other specializations each
// require one completed, empty, single-parameter base. Check the template
// pattern and all substituted declarations, never instantiate a member.
    struct UnitPolicies {
        const ClassEntity* policy=nullptr;
        const ClassEntity* position=nullptr;
        const ClassEntity* narrow=nullptr;
        const ClassEntity* family=nullptr;
        const Identifier* element=nullptr;
        const FunctionEntity* methods[5]{};
        struct Role {
            const ClassSpecifier* written=nullptr;
            const ClassEntity* derived=nullptr;
            const ClassEntity* base=nullptr;
        };
        Role roles[5]{};
        bool position_seen=false;
    } units_;
    static int unit_slot(FundamentalType k) {
        switch(k) {
        case FundamentalType::Char:return 0;
        case FundamentalType::WcharT:return 1;
        case FundamentalType::Char16T:return 2;
        case FundamentalType::Char32T:return 3;
        case FundamentalType::Char8T:return 4;
        default:return -1;
        }
    }
    static int unit_argument(const NameComponent& part) {
        using K=TokenKind;
        if(!invoke_component(part,1))return -1;
        const auto& a=part.arguments[0];
        if(!a.type||a.expression||a.pack||a.type->specifiers.size!=1||
           !selector_empty_declarator(a.type->declarator))return -1;
        const auto& token=a.type->specifiers[0];
        if(search_word(token,K::KW_CHAR))return 0;
        if(search_word(token,K::KW_WCHAR_T))return 1;
        if(search_word(token,K::KW_CHAR16_T))return 2;
        if(search_word(token,K::KW_CHAR32_T))return 3;
        if(search_word(token,K::KW_CHAR8_T))return 4;
        return -1;
    }
    bool unit_empty(const ClassEntity* c) {
        return c&&c->complete&&c->empty&&!c->anonymous&&c->name&&c->key==TokenKind::KW_STRUCT&&
            c->scope&&c->scope->entity==c&&c->scope->kind==ScopeKind::Class&&!c->scope->directives&&
            !c->member_count&&!c->members&&!c->dynamic&&!c->polymorphic&&!c->user_declared_constructor&&
            !c->has_conversion_functions&&!c->members_initialized&&!c->inherits_constructors&&!c->dependent_bases&&
            !c->alignment_request&&!c->pack&&!c->packed&&!c->may_alias&&c->layout==FactState::NotStarted&&
            c->type&&c->type->kind==TypeKind::Class&&c->type->entity==c&&!c->type->cv&&
            c->type->target==target_model::Target::Linux;
    }
    bool unit_primary(const ClassEntity* c,const Scope* ns,const NameComponent& part,TokenKind key) {
        const auto* f=c?c->templ:nullptr;
        return f&&forwards_.contains(c)&&invoke_tag(c,ns,part)&&c->key==key&&
            ((!c->complete&&!c->scope&&!f->definition)||
             (key==TokenKind::KW_CLASS&&forwards_.pending_position(c)))&&
            f->role==TemplateRole::Template&&f->head&&f->head->count==1&&
            (!f->head->defaults||!f->head->defaults[0])&&!f->partials&&!f->partial_positions&&!f->explicit_specialization;
    }
    const Binding* unit_alias(const Decl* a,const ClassEntity* c) {
        if(!a||a->kind!=DeclKind::Alias)return nullptr;
        const auto& alias=static_cast<const AliasDecl&>(*a);
        const auto* b=alias.declared;
        if(!b||!c||!c->scope||!alias.type||!alias.name||alias.attributes||b->kind!=BindingKind::TypeAlias||
           b->access!=Access::Public||b->hidden||b->invisible||b->introduced_by_using||b->aligned_alias||
           b->name!=alias.name||b->declared_in!=c->scope||!b->entity||b->entity->kind!=EntityKind::Typedef||
           b->entity->owner!=c->scope||b->entity->name!=alias.name||!binding_identity(b))return nullptr;
        const auto* e=graph_.names.find(c->scope,b->name);
        return e&&e->type==b&&!e->tag&&!e->value&&!e->functions?b:nullptr;
    }
    // Explicit specializations have no dependent template-definition
    // context. Their first cache binding can come from an earlier alias.
    // The analyzer declares the injected class name just before resolving
    // the bases. The character classes have no nested directives or
    // friends capable of changing the enclosing lookup during their bodies.
    uint32_t unit_point(const ClassEntity* c) {
        if(!c||!c->scope||!c->name)return 0;
        const auto* e=graph_.names.find(c->scope,c->name);
        const auto* b=e?e->type:nullptr;
        if(!b||b->kind!=BindingKind::Type||b->name!=c->name||b->declared_in!=c->scope||
           b->entity!=c||!b->hidden||b->invisible||b->introduced_by_using||b->key!=c->key||
           !same_type(b->type,c->type)||!b->ordinal||b->ordinal>graph_.bindings)return 0;
        return b->ordinal;
    }
    bool unit_policy_char(const ClassSpecifier& w,const ClassEntity* primary) {
        if(w.members.size!=3||!w.members[0]||w.members[0]->kind!=DeclKind::Alias)return false;
        const auto* b=static_cast<const AliasDecl*>(w.members[0])->declared;
        const auto* scope=b?b->declared_in:nullptr;
        if(!scope||!scope->entity||scope->entity->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(scope->entity);
        if(!unit_empty(c)||c->scope!=scope||c->owner!=primary->owner||c->base_count!=1||!c->bases||
           c->bases->is_virtual||c->bases->offset||c->bases->access!=Access::Public||c->bases->next||
           !c->bases->base||c->bases->base->kind!=EntityKind::Class)return false;
        const auto* base=static_cast<const ClassEntity*>(c->bases->base);
        const auto* name=w.bases[0].name;
        const auto point=unit_point(c);
        if(!point||!unit_serviced_.contains(base)||!plain_name(name)||name->last().identifier!=base->name||
           !element_namespace(c->owner,name,base->owner,2,1,point))return false;
        const auto* state=unit_alias(w.members[0],c);
        const auto* offset=unit_alias(w.members[1],c);
        const auto* pos=unit_alias(w.members[2],c);
        if(!state||!offset||!pos||state->ordinal<=point||offset->ordinal<=state->ordinal||
           pos->ordinal<=offset->ordinal||!isolated_at(c->owner,pos->ordinal)||
           scope->bindings!=state||state->next!=offset||offset->next!=pos||pos->next||
           state->type->kind!=TypeKind::Class||state->type->cv||
           (!inert_opaque_classes_.contains(ClassOf(state->type))&&(!mb_.forward||ClassOf(state->type)!=mb_.record))||
           !wide_signed(offset->type)||offset->type->cv||pos->type->kind!=TypeKind::Class||pos->type->cv)
            return false;
        const auto* record=ClassOf(state->type);
        const auto* st=invocation_name(static_cast<const AliasDecl*>(w.members[0])->type);
        const auto* off=static_cast<const AliasDecl*>(w.members[1])->type;
        const auto* id=invocation_name(static_cast<const AliasDecl*>(w.members[2])->type);
        const auto* p=ClassOf(pos->type);
        const auto* pf=p?p->templ:nullptr;
        if(!record||record->owner!=graph_.global||!plain_name(st)||!st->global||st->components.size!=1||
           st->last().identifier!=record->name||st->typename_keyword||off->specifiers.size!=1||
           !selector_empty_declarator(off->declarator)||!search_word(off->specifiers[0],TokenKind::KW_LONG)||
           !id||id->global||id->typename_keyword||id->dependent_qualifier||id->components.size!=1||
           !invoke_component(id->last(),1)||!pf||!unit_primary(pf->pattern,c->owner,id->last(),TokenKind::KW_CLASS)||
           p->complete||p->scope||p->layout!=FactState::NotStarted||pf->definition_state!=FactState::NotStarted||
           pf->specialization_location!=id->last().location||pf->explicit_specialization||
           pf->argument_count!=1||!pf->arguments||!same_type(pf->arguments[0],state->type))return false;
        const auto& a=id->last().arguments[0];
        if(a.expression||a.pack||!expected_param_name(invocation_name(a.type),state->name))return false;
        units_.policy=primary;
        units_.narrow=c;
        units_.position=p;
        return true;
    }

    // The dependent body has no evaluated expression facts. Keep its
    // exact own parameters and induction variable throughout. This is a
    // proof of a deferred pattern only, never of a valid caller extent.
    using UnitNames=std::array<const Identifier*,3>;
    static bool unit_read(const Expr* e,const Identifier* base,const Identifier* index) {
        if(!e||e->kind!=ExprKind::Subscript||e->facts)return false;
        const auto& r=static_cast<const SubscriptExpr&>(*e);
        return !r.extended_subscript&&r.multi_arguments.empty()&&iterator_id(r.base,base)&&iterator_id(r.index,index);
    }
    const Identifier* unit_index(const FunctionEntity* f,const Decl* d,const UnitNames& args) {
        if(!d||d->kind!=DeclKind::Simple)return nullptr;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.attributes||s.decomposition||s.declarators.size!=1||s.specifiers.size!=1||
           s.specifiers[0].kind!=DeclSpecKind::Name)return nullptr;
        const auto& x=s.declarators[0];
        const auto* b=x.declared;
        if(!b||b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||!b->name||
           b->next||b->hidden||b->invisible||b->introduced_by_using||!b->declared_in||
           b->declared_in->kind!=ScopeKind::Block||!enclosing_scope(f->scope,b->declared_in)||
           b->entity->owner!=b->declared_in||b->entity->name!=b->name||!same_type(b->entity->type,b->type)||
           !wide_unsigned(b->type)||b->type->cv||!search_scalar_declarator(x.declarator)||
           !expected_param_name(x.declarator->name,b->name)||!x.initializer||
           x.initializer->kind!=InitializerKind::Assign||!x.initializer->arguments.empty()||
           !iterator_literal(x.initializer->expression,"0"))return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* slot=graph_.names.find(v->owner,b->name);
        if(!slot||slot->value!=b||v->is_static||v->is_extern||v->is_thread_local||v->constructor||
           v->alignment_request||v->is_constexpr||v->c_scope_cleanup||v->member||v->structured_binding||
           v->uninitialized||!unit_size_name(s.specifiers[0],v->owner,b->type))return nullptr;
        for(const auto* arg:args)if(arg==b->name)return nullptr;
        return b->name;
    }
    bool unit_size_name(const DeclSpecifier& spec,const Scope* lexical,const Type* t) {
        const auto* n=spec.kind==DeclSpecKind::Name?spec.name:nullptr;
        if(!plain_name(n)||n->components.size!=2||
           !element_namespace(lexical,n,units_.policy->owner,1))return false;
        const auto* e=graph_.names.find(units_.policy->owner,n->last().identifier);
        const auto* alias=e?e->type:nullptr;
        return alias&&alias->kind==BindingKind::TypeAlias&&alias->introduced_by_using&&
            !e->value&&!e->functions&&binding_identity(alias)&&same_type(t,alias->type)&&wide_unsigned(t)&&!t->cv;
    }
    bool unit_length(const FunctionEntity* f,const UnitNames& p,const CompoundItems& stmts,const Identifier* var) {
        const auto* i=unit_index(f,iterator_declaration(stmts[0],DeclKind::Simple),p);
        if(!i||!stmts[1]||stmts[1]->kind!=StmtKind::While||stmts[1]->selection_init)return false;
        const auto& loop=static_cast<const ConditionalLoopStmt&>(*stmts[1]);
        const auto* test=iterator_binary(loop.condition.expression,TokenKind::OP_NE);
        if(loop.condition.declaration||!test||!unit_read(test->left,p[0],i)||
           !test->right||test->right->facts||test->right->kind!=ExprKind::FunctionalCast)return false;
        const auto& zero=static_cast<const FunctionalCastExpr&>(*test->right);
        return zero.type.size==1&&zero.type[0].kind==DeclSpecKind::Name&&
            expected_param_name(zero.type[0].name,var)&&!zero.compound_type&&!zero.aggregate&&
            !zero.compound_storage&&!zero.compound_static&&!zero.compound_static_copy&&zero.arguments.empty()&&
            zero.braced&&zero.braced->elements.empty()&&!zero.braced->facts&&
            iterator_increment(loop.body,i,true)&&iterator_id(inert_return(stmts[2]),i);
    }
    bool unit_methods_loop(const FunctionEntity* f,const UnitNames& p,const CompoundItems& stmts,bool scan) {
        using K=TokenKind;
        if(!stmts[0]||stmts[0]->kind!=StmtKind::For||stmts[0]->selection_init)return false;
        const auto& loop=static_cast<const ForStmt&>(*stmts[0]);
        const auto* i=unit_index(f,loop.init_declaration,p);
        const auto* test=loop.condition?iterator_binary(loop.condition->expression,K::OP_LT):nullptr;
        const auto* op=loop.iteration;
        if(!i||loop.init_expression||!test||loop.condition->declaration||!iterator_id(test->left,i)||
           !iterator_id(test->right,p[scan?1:2])||!op||op->kind!=ExprKind::Unary||op->facts||
           !loop.body||loop.body->selection_init)return false;
        const auto& inc=static_cast<const UnaryExpr&>(*op);
        if(inc.alternative||inc.op!=K::OP_INC||!iterator_id(inc.operand,i))return false;
        const auto* tail=inert_return(stmts[1]);
        if(scan) {
            const auto* branch=search_if(loop.body);
            const auto* cond=branch?branch->condition.expression:nullptr;
            if(!cond||cond->kind!=ExprKind::Call||cond->facts||!tail||tail->kind!=ExprKind::KeywordLiteral||
               tail->facts||static_cast<const KeywordLiteralExpr*>(tail)->keyword!=K::KW_NULLPTR)return false;
            const auto& args=static_cast<const CallExpr&>(*cond);
            const auto* found=iterator_binary(inert_return(branch->then_branch),K::OP_PLUS);
            const auto* eq=units_.methods[0];
            if(!eq||!iterator_id(args.callee,eq->name)||eq->owner!=f->owner||i==eq->name||
               !query_lookup(f->owner,eq,false))return false;
            for(const auto* arg:p)if(arg==eq->name)return false;
            return args.arguments.size==2&&unit_read(args.arguments[0],p[0],i)&&iterator_id(args.arguments[1],p[2])&&
                found&&iterator_id(found->left,p[0])&&iterator_id(found->right,i);
        }
        const auto* block=iterator_block(loop.body,2);
        if(!block||!iterator_literal(tail,"0"))return false;
        for(unsigned j=0;j<2;++j) {
            const auto* branch=search_if((*block)[j]);
            const auto* less=branch?iterator_binary(branch->condition.expression,K::OP_LT):nullptr;
            if(!less||(*block)[j]->selection_init||!unit_read(less->left,p[j],i)||
               !unit_read(less->right,p[1-j],i))return false;
            const auto* value=inert_return(branch->then_branch);
            if(!j) {
                if(!value||value->kind!=ExprKind::Unary||value->facts)return false;
                const auto& neg=static_cast<const UnaryExpr&>(*value);
                if(neg.alternative||neg.op!=K::OP_MINUS)return false;
                value=neg.operand;
            }
            if(!iterator_literal(value,"1"))return false;
        }
        return true;
    }
    std::unordered_set<const ClassEntity*> unit_serviced_;
    bool unit_pointer(const Type* t,const Type* value) {
        return checked_type(t)&&t->kind==TypeKind::Pointer&&!t->cv&&checked_type(t->element)&&
            t->element->cv==kConst&&same_type(t->element->unqualified,value);
    }
    bool unit_method(const ClassEntity* c,const Binding* b,const Type* value,unsigned role,const FunctionDecl* d) {
        using K=TokenKind;
        const auto* f=function(b);
        const auto* t=f?f->type:nullptr;
        if(!f||!step(f->definition_location)||!f->name||!f->member||!f->is_static||!f->inline_member||
           !f->is_inline||!f->defined||!f->is_constexpr||!f->nothrow||f->noexcept_pending||f->explicit_object||
           f->is_consteval||f->always_inline||f->gnu_inline||f->noreturn||f->naked||f->overloadable||
           f->implicit||f->constructor||f->destructor||f->is_virtual||f->c_linkage||
           f->has_implicit_object()||f->is_operator||f->templated||f->deleted||f->defaulted||f->unavailable||
           f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||f->contracts||
           f->constraint_predicate||f->default_arguments||f->demands||f->last_demand||f->demand_node||
           f->definition_demanded||f->odr_use_observations||f->used||f->instantiation!=FactState::NotStarted||
           f->owner!=c->scope||b->access!=Access::Public||f->name!=b->name||!query_lookup(c->scope,f,false)||
           !same_type(b->type,t)||t->kind!=TypeKind::Function||t->variadic||t->function_cv||
           !t->params||t->param_count!=(role<2?2u:role==2?1u:3u)||!f->parameters||
           !checked_type(t->element)||t->element->cv||!f->body||!f->body->body)return false;
        const auto* result=t->element;
        if(role==3) {if(!unit_pointer(result,value))return false;}
        else if(role==2) {if(!wide_unsigned(result))return false;}
        else if(result->kind!=TypeKind::Fundamental||
                result->fundamental!=(role<2?FundamentalType::Bool:FundamentalType::Int))return false;
        for(unsigned i=0;i<t->param_count;++i) {
            const auto* arg=t->params[i];
            if(!checked_type(arg)||arg->cv)return false;
            if(role<2||(role==3&&i==2)) {if(!same_type(arg,value))return false;}
            else if(i==0||(role==4&&i==1)) {if(!unit_pointer(arg,value))return false;}
            else if(!wide_unsigned(arg))return false;
        }
        if(!d) {
            const auto* pattern=units_.methods[role];
            return pattern&&PatternOf(f)==pattern&&f->instantiated&&!f->scope&&
                pattern->parameters==f->parameters&&pattern->name==f->name&&f->body->body==pattern->body->body&&
                f->definition_location==pattern->definition_location&&deferred_byte_operations_.insert(f).second;
        }
        const auto* decl=d->declarator;
        if(f->templ||PatternOf(f)||!byte_definition(*d,f)||d->declared!=b||
           f->definition_location!=d->location+1||f->scope->parent!=c->scope||
           !decl||!expected_param_name(decl->name,f->name)||decl->attributes||decl->nested||
           decl->pack!=PackPosition::None||decl->abstract||decl->c_prototype_star||decl->c_nested_type_attributes||
           decl->suffixes.size!=1||f->parameters->has_defaults||f->parameters->ellipsis||
           d->specifiers.size!=(role==3?4u:3u)||!search_word(d->specifiers[0],K::KW_STATIC)||
           !search_word(d->specifiers[1],K::KW_CONSTEXPR))return false;
        const auto& suffix=decl->suffixes[0];
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||
           suffix.qualifiers.size!=1||suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||
           suffix.qualifiers[0].noexcept_operand)return false;
        const auto& spec=d->specifiers[2];
        const auto unit_name=[&](const DeclSpecifier& token){
            return token.kind==DeclSpecKind::Name&&expected_param_name(token.name,units_.element);
        };
        if(role==3) {
            if(!cast_reference_declarator(decl,K::OP_STAR,false,true)||!search_word(spec,K::KW_CONST)||
               !unit_name(d->specifiers[3]))return false;
        }else if(!decl->pointers.empty()||(role==2?!unit_size_name(spec,c->scope,result):
                  !search_word(spec,role<2?K::KW_BOOL:K::KW_INT)))return false;
        UnitNames names{};
        auto* param=f->scope->bindings;
        for(unsigned i=0;i<t->param_count;++i) {
            const auto* p=f->parameters->parameters[i];
            const auto* a=p->declarator;
            const auto* arg=t->params[i];
            if(!param||!param->name||!a||!expected_param_name(a->name,param->name)||
               !exchange_parameter(f->scope,param,param->name,arg)||param->name==units_.element)return false;
            if(arg->kind==TypeKind::Pointer) {
                if(!cast_reference_declarator(a,K::OP_STAR,false,false)||p->specifiers.size!=2||
                   !search_word(p->specifiers[0],K::KW_CONST)||!unit_name(p->specifiers[1]))return false;
            }else if(!search_scalar_declarator(a)||p->specifiers.size!=1||
                      (arg->kind==TypeKind::Fundamental?!unit_size_name(p->specifiers[0],c->scope,arg):
                       !unit_name(p->specifiers[0])))return false;
            names[i]=param->name;
            param=param->next;
        }
        const auto* stmts=iterator_block(d->body.body,role<2?1u:role==2?3u:2u);
        if(!stmts||param)return false;
        if(role<2) {
            const auto* test=iterator_binary(inert_return((*stmts)[0]),role?K::OP_LT:K::OP_EQ);
            if(!test||!iterator_id(test->left,names[0])||!iterator_id(test->right,names[1]))return false;
        }else if(role==2?!unit_length(f,names,*stmts,units_.element):!unit_methods_loop(f,names,*stmts,role==3))
            return false;
        units_.methods[role]=f;
        return deferred_byte_operations_.insert(f).second;
    }
    bool unit_family_class(const ClassEntity* c) const {
        return c&&units_.family&&(c==units_.family||(c->templ&&c->templ->pattern==units_.family));
    }
    bool unit_members(const ClassEntity* c,const Type* value,const ClassSpecifier* w) {
        const auto* first=c->scope->bindings;
        if(!first||!first->entity||first->entity->kind!=EntityKind::Typedef||
           first->kind!=BindingKind::TypeAlias||first->declared_in!=c->scope||first->access!=Access::Public||
           !first->name||first->introduced_by_using||first->hidden||first->invisible||first->aligned_alias||
           !same_type(first->type,value)||!binding_identity(first))return false;
        if(w) {
            if(unit_alias(w->members[0],c)!=first)return false;
            const auto* id=invocation_name(static_cast<const AliasDecl*>(w->members[0])->type);
            if(!expected_param_name(id,units_.element))return false;
        }else if(first->name!=units_.family->scope->bindings->name)return false;
        const auto* item=first->next;
        for(unsigned i=0;i<5;++i) {
            const Decl* d=w?w->members[i+1]:nullptr;
            if((w&&(!d||d->kind!=DeclKind::Function))||!item||
               !unit_method(c,item,value,i,static_cast<const FunctionDecl*>(d)))return false;
            item=item->next;
        }
        return !item;
    }
    bool unit_template(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||grouped_observation_||allocation_role_||analyzer_.c_source()||unexpected_enrolled_||expected_provider_witness_||
           !owner||owner->kind!=ScopeKind::Namespace||owner==graph_.global||
           !t.parameters||t.kind!=DeclKind::Template||TemplateConstraint(t)||
           !t.declaration||t.declaration->kind!=DeclKind::Class||
           (!t.parameters->parameters.empty()&&(!units_.policy||units_.family)))return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        const auto* n=w?w->name:nullptr;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           w->key!=TokenKind::KW_STRUCT||w->attributes||w->pack||w->final||!n->last().identifier)return false;
        const auto* e=graph_.names.find(owner,n->last().identifier);
        const auto* b=e?e->tag:nullptr;
        if(!b||!b->entity||b->entity->kind!=EntityKind::Class||b!=e->type||e->value||
           b->hidden||b->invisible||!binding_identity(b)||!isolated_at(owner,b->ordinal))return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        const auto* f=c->templ;
        if(!invoke_tag(c,owner,n->last())||!f||f->role!=TemplateRole::Template||f->partial||f->pattern||
           f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||
           f->alias_stand_in||f->partials||f->partial_positions)return false;
        if(!t.parameters->parameters.empty()) {
            if(!invoke_component(n->last(),0)||w->has_base_clause||
               !w->bases.empty()||w->members.size!=6||!unit_empty(c)||c->bases||c->base_count||
               f->definition!=w||!isolated_at(owner,f->definition_ordinal)||c->scope->parent!=f->definition_parameters||
               !probe_head(t,f->head,f->definition_parameters,owner))return false;
            const auto* p=f->head->parameters[0];
            if(!p->name||!p->type||p->type->kind!=TypeKind::TemplateParameter||p->type->entity!=p)return false;
            units_.element=p->name;
            if(!unit_members(c,p->type,w))return false;
            units_.family=c;
            return true;
        }
        const auto slot=unit_argument(n->last());
        if(slot<0||units_.roles[slot].written||!unit_primary(c,owner,n->last(),TokenKind::KW_STRUCT)||
           !w->has_base_clause||w->bases.size!=1||!invoke_base(w->bases[0],false))return false;
        if(!slot) {
            if(units_.policy||!unit_policy_char(*w,c))return false;
        }else {
            const auto* base=w->bases[0].name;
            if(!units_.family||units_.policy!=c||!w->members.empty()||
               !base||base->components.size!=4||unit_argument(base->last())!=slot||
               !invoke_tag(units_.family,units_.family->owner,base->last()))return false;
        }
        units_.roles[slot].written=w;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool unit_instance(const SpecializationKey& key,const Entity* e,bool opaque_source) {
        if(!views_.primary&&e&&e==streams_.policy[0].dependent)
            return !opaque_source&&forwards_.instance(key,e);
        if(!units_.policy||!key.primary||(key.primary!=units_.policy&&key.primary!=units_.family&&
            key.primary!=units_.position->templ->pattern))
            return opaque_source||forwards_.instance(key,e);
        if(opaque_source)return false;
        if(!e||e->kind!=EntityKind::Class||key.count!=1||!key.arguments)return false;
        const auto* c=static_cast<const ClassEntity*>(e);
        const auto* f=c->templ;
        if(!f||f->role!=TemplateRole::Specialization||f->arguments!=key.arguments||f->argument_count!=1||
           f->pattern!=key.primary||f->dependent||f->explicit_instantiation||f->extern_instantiation||
           f->partial||f->alias_stand_in||f->primary_arguments||
           // One default per alias. Finishing the audited narrow class also
           // forms the policy in the partial and its member alias.
           // A separately audited owner alias accounts for one more
           // request only for that same narrow explicit specialization.
           f->dependent_repeats!=unsigned(views_.primary&&key.primary==units_.policy)+
               2u*unsigned(view_complete_&&c==units_.narrow)+unsigned(forwards_.narrow_alias(c))+
               3u*unsigned(text_owner_.narrow&&c==text_owner_.policy)+
               unsigned(c==units_.position&&stream_.alias)+stream_extra(c)+wide_string_requests(c)||f->definition||
           f->definition_parameters||c->owner!=f->pattern->owner||c->name!=f->pattern->name)return false;
        if(c==units_.position) {
            if(units_.position_seen)return false;
            units_.position_seen=true;
            return true;
        }
        const auto* value=key.arguments[0];
        if(!checked_type(value)||value->kind!=TypeKind::Fundamental||value->cv||
           value->target!=target_model::Target::Linux||!unit_empty(c)||f->definition_state!=FactState::Done)return false;
        const auto slot=unit_slot(value->fundamental);
        if(slot<0||!units_.roles[slot].written)return false;
        auto& r=units_.roles[slot];
        if(key.primary==units_.policy) {
            if(r.derived||!f->explicit_specialization||f->specialization_location!=forwards_.policy_point(c,r.written->name->last().location)||
               (!slot?c!=units_.narrow:c->scope->bindings!=nullptr)||c->base_count!=1||!c->bases||
               c->bases->is_virtual||c->bases->access!=Access::Public||c->bases->offset||c->bases->next)return false;
            // Reconcile the written namespace against this specialization's
            // own declaration point, including the empty wide classes.
            if(slot) {
                const auto point=unit_point(c);
                const auto* base=r.written->bases[0].name;
                if(!point||!element_namespace(c->owner,base,units_.family->owner,3,1,point))return false;
            }
            r.derived=c;
            return true;
        }
        if(key.primary!=units_.family||!slot||r.base||f->explicit_specialization||c->base_count||c->bases||
           f->specialization_location!=r.written->bases[0].name->last().location||!unit_members(c,value,nullptr))return false;
        r.base=c;
        return true;
    }
    bool unit_finish() {
        if(!stream_finish())return false;
        if(!units_.policy)return true;
        if(!units_.family||!units_.position_seen||!units_.roles[0].derived)return false;
        for(unsigned i=1;i<5;++i) {
            const auto& role=units_.roles[i];
            if(i==4&&edition_<20&&!role.written)break;
            if(!role.derived||!role.base||role.derived->bases->base!=role.base)return false;
        }
        return true;
    }

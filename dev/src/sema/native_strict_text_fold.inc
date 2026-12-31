// SPDX-License-Identifier: Apache-2.0
// Declaration-only unsigned code-unit recurrence. Both the source pattern
// and its concrete clone must have the checked body. No caller establishes
// a readable range here: exactly one dormant wrapper may name the clone,
// no external demands or emissions, and no other specialization is legal.
    struct TextFold {
        const FunctionEntity *pattern=nullptr,*wrapper=nullptr,*concrete=nullptr;
        const Binding* word=nullptr;
        const Expr* call=nullptr;
        bool reconciled=false;
    } fold_;
    bool fold_signature(const FunctionEntity* f,const Binding* word,bool pattern,bool selected) {
        if(!f||!f->name||!f->defined||!f->is_constexpr||f->is_consteval||!f->nothrow||
           !f->is_inline||!f->inline_member||f->templated!=pattern||f->instantiated!=selected||
           f->instantiation!=(selected?FactState::Done:FactState::NotStarted)||!f->exception_spec||
           f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||f->excluded_instantiation||
           f->internal_linkage||f->c_linkage||f->is_operator||f->deleted||f->defaulted||f->implicit||
           f->contracts||f->member||f->is_virtual||f->explicit_object||f->default_arguments||
           f->constraint_predicate||f->denotes||f->always_inline||f->gnu_inline||f->naked||f->noreturn||
           f->unavailable||f->overloadable||f->unanalyzed_body||f->noexcept_pending||
           f->builtin!=BuiltinFunction::None||!explicit_abi_supported(f)||!f->scope||
           f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||f->scope->directives||
           f->used||f->definition_demanded!=selected||f->odr_use_observations!=unsigned(selected)||
           bool(f->demand_node)!=selected||graph_.asm_label(f)||graph_.symbol_attributes(f)||
           graph_.throw_specification(f)||!f->body||!f->body->body||f->body->try_block||
           f->body->ctor_initializer||f->body->reserved_call)return false;
        const auto* a=f->scope->bindings;
        const auto* b=a?a->next:nullptr;
        const auto* t=f->type;
        if(!b||!a->name||!b->name||b->name==a->name||b->next||!checked_type(t)||
           t->kind!=TypeKind::Function||t->cv||t->function_cv||t->variadic||
           t->target!=target_model::Target::Linux||t->param_count!=2||!t->params||
           !t->params[0]||!same_type(t->element,word->type)||!same_type(t->params[1],word->type)||
           !exchange_parameter(f->scope,a,a->name,t->params[0])||
           !exchange_parameter(f->scope,b,b->name,t->params[1]))return false;
        if(!pattern)return search_type(t->params[0],SearchType::Read);
        const auto* type=t->params[0];
        const auto* p=HeadOf(f)->parameters[0];
        return type->kind==TypeKind::Pointer&&!type->cv&&checked_type(type->element)&&
            type->element->cv==kConst&&same_type(type->element->unqualified,p->type);
    }
    const Binding* fold_header(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner,bool pattern) {
        using K=TokenKind;
        const auto* b=d.declared;
        if(!f||!tag_mode(owner)||f->owner!=owner||!owner->parent||owner->parent->parent!=graph_.global||
           f->primary||PatternOf(f)||ArgumentsOf(f)||!f->parameters||!b||b->entity!=f||b->name!=f->name||
           b->kind!=BindingKind::Function||!same_type(b->type,f->type)||!probe_name(d.declarator,b,owner,true)||
           f->definition_location!=d.location+1||!isolated_at(owner,f->definition_ordinal)||d.attributes||
           d.specifiers.size!=2||!search_word(d.specifiers[0],K::KW_CONSTEXPR))return nullptr;
        const auto* e=graph_.names.find(owner,f->name);
        const auto& suffix=d.declarator->suffixes[0];
        const auto* args=suffix.parameters;
        if(!e||e->type||e->value!=b||e->tag||!e->functions||e->functions->next||e->functions->binding!=b||
           suffix.kind!=DeclaratorSuffixKind::Function||!args||args!=f->parameters||args->has_defaults||
           args->ellipsis||args->parameters.size!=2||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand||
           suffix.qualifiers[0].noexcept_operand||RequiresClause(&suffix))return nullptr;
        const auto* word=projection_alias(owner,d.specifiers[1],FundamentalType::UnsignedLongInt);
        const auto* x=args->parameters[0];
        const auto* y=args->parameters[1];
        if(!word||!fold_signature(f,word,pattern,false)||d.body.body!=f->body->body||
           f->scope->parent!=(pattern?f->template_parameters:owner)||!x||!y||x->explicit_object||y->explicit_object||
           x->default_argument||y->default_argument||!cast_reference_declarator(x->declarator,K::OP_STAR,false,false)||
           !expected_param_name(x->declarator->name,f->scope->bindings->name)||x->specifiers.size!=2||
           !search_word(x->specifiers[0],K::KW_CONST)||!iterator_name(y->declarator,false)||
           !expected_param_name(y->declarator->name,f->scope->bindings->next->name)||y->specifiers.size!=1||
           projection_alias(f->scope,y->specifiers[0],FundamentalType::UnsignedLongInt)!=word)return nullptr;
        const auto& unit=x->specifiers[1];
        if(pattern) {
            const auto* p=HeadOf(f)->parameters[0];
            if(unit.kind!=DeclSpecKind::Name||!expected_param_name(unit.name,p->name))return nullptr;
        }else if(!byte_definition(d,f)||!search_word(unit,K::KW_CHAR))return nullptr;
        return word;
    }
    const VariableEntity* fold_slot(const Decl* d,const Binding* word,const Scope* parent,bool typed) {
        const auto* s=d&&d->kind==DeclKind::Simple?static_cast<const SimpleDecl*>(d):nullptr;
        if(!s||s->attributes||s->decomposition||s->declarators.size!=1||s->specifiers.size!=1||
           projection_alias(parent,s->specifiers[0],FundamentalType::UnsignedLongInt)!=word)return nullptr;
        const auto& x=s->declarators[0];
        const auto* v=writer_variable(&x,false);
        if(!v||!v->defined||v->owner->parent!=parent||v->owner->directives||v->owner->bindings!=x.declared||
           x.declared->next||!same_type(v->type,word->type)||!probe_name(x.declarator,x.declared,v->owner,false)||
           v->templ||v->is_inline||v->uninitialized||v->init_capture||x.initializer->array_copy||
           x.initializer->array_element||x.initializer->parenthesized_aggregate||
           graph_.symbol_attributes(v)||graph_.asm_label(v))return nullptr;
        const auto* entry=graph_.names.find(v->owner,v->name);
        const auto* e=x.initializer->expression;
        if(!entry||entry->value!=x.declared||!expected_literal(e,"0")||
           (typed?!query_number(Query{},e,0,QueryAtom::Size,true):bool(e->facts)))return nullptr;
        return v;
    }
    // The clone preserves dependence bits from the primary's subscript.
    // Check the concrete types, material conversions and entity identities
    // independently of these flags. The result uses implicit move on return.
    bool fold_node(const Expr* e,SearchType type,ValueCategory category,const Entity* entity,
                   bool dependent,SearchType dest=SearchType::None,bool init=false) {
        if(!e||!step(e->location)||e->adl_only||e->explicit_c_extension||!e->facts)return false;
        const auto& x=*e->facts;
        if(x.flags!=(dependent?uint32_t(kDependentUse|kValueDependentUse):0u)||x.entity!=entity||
           x.category!=category||!search_type(x.type,type)||(entity&&!same_type(entity->type,x.type)))return false;
        const auto* c=x.conversion;
        if(dest==SearchType::None)return !c;
        const auto first=category==ValueCategory::PRValue?LvalueTransform::None:LvalueTransform::LvalueToRvalue;
        return pair_standard(c)&&!c->argument&&!c->constructor&&!c->rvalue_reference&&c->initialization==init&&
            c->first==first&&c->second==(dest==type?ValueConversion::None:ValueConversion::IntegralConversion)&&
            search_type(c->target,dest)&&search_type(c->result,dest);
    }
    // Accept any positive, decimal, int-representable multiplier. Check
    // both the primary spelling and the converted constant in its clone.
    static unsigned fold_factor(const Expr* e) {
        if(!e||e->kind!=ExprKind::Literal)return 0;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        const auto& t=l.spelling;
        if(l.floating||l.imaginary||l.has_string_value||l.bit_int||!t.text||!t.length||t.length>10||
           t.text[0]=='0')return 0;
        uint64_t n=0;
        for(uint32_t i=0;i<t.length;++i) {
            const char c=t.text[i];
            if(c<'0'||c>'9')return 0;
            n=n*10+unsigned(c-'0');
        }
        return n<=2147483647u?unsigned(n):0u;
    }
    bool fold_body(const FunctionEntity* f,const TemplateHead* h,const Binding* word,bool typed) {
        using K=TokenKind;using S=SearchType;using V=ValueCategory;using A=QueryAtom;
        const auto* items=iterator_block(f->body->body,3);
        if(!items||!(*items)[0]||!(*items)[1]||!(*items)[2]||(*items)[1]->kind!=StmtKind::For||
           (*items)[0]->selection_init||(*items)[1]->selection_init||(*items)[2]->selection_init)return false;
        const auto& loop=static_cast<const ForStmt&>(*(*items)[1]);
        const auto* acc=fold_slot(iterator_declaration((*items)[0],DeclKind::Simple),word,f->scope,typed);
        const auto* i=acc?fold_slot(loop.init_declaration,word,acc->owner,typed):nullptr;
        const auto* text=f->scope->bindings->entity;
        const auto* size=f->scope->bindings->next->entity;
        if(!i||loop.init_expression||!loop.condition||loop.condition->declaration||!loop.body||
           loop.body->selection_init||text->name==acc->name||size->name==acc->name||text->name==i->name||
           size->name==i->name||i->name==acc->name)return false;
        for(const auto* v:{text,size,static_cast<const Entity*>(i),static_cast<const Entity*>(acc)})
            if(v->name==h->parameters[0]->name||v->name==h->parameters[1]->name)return false;
        const auto binary=[&](const Expr* e,K op,ExprKind kind=ExprKind::Binary) {
            const auto* b=expected_binary(e,op,kind);
            return b&&b==e&&!b->alternative&&bool(b->facts)==typed?b:nullptr;
        };
        const auto* less=binary(loop.condition->expression,K::OP_LT);
        const auto* inc=loop.iteration&&loop.iteration->kind==ExprKind::Unary?
            static_cast<const UnaryExpr*>(loop.iteration):nullptr;
        const auto* set=binary(iterator_statement(loop.body),K::OP_ASS,ExprKind::Assign);
        const auto* sum=set?binary(set->right,K::OP_PLUS):nullptr;
        const auto* mul=sum?binary(sum->left,K::OP_STAR):nullptr;
        const auto* cast=sum&&sum->right&&sum->right->kind==ExprKind::Cast?static_cast<const CastExpr*>(sum->right):nullptr;
        const auto* load=cast&&cast->operand&&cast->operand->kind==ExprKind::Subscript?
            static_cast<const SubscriptExpr*>(cast->operand):nullptr;
        const auto* tail=inert_return((*items)[2]);
        if(!less||!inc||inc->alternative||inc->op!=K::OP_INC||!mul||!fold_factor(mul->right)||
           !load||cast->cast!=K::KW_STATIC_CAST||load->extended_subscript||!load->multi_arguments.empty()||
           !writer_id(less->left,i,typed)||!writer_id(less->right,size,typed)||!writer_id(inc->operand,i,typed)||
           !writer_id(set->left,acc,typed)||!writer_id(mul->left,acc,typed)||!writer_id(load->base,text,typed)||
           !writer_id(load->index,i,typed)||!tail||tail->kind!=ExprKind::Id||tail->adl_only||
           !unqualified_id(tail,acc->name))return false;
        if(!typed)return !inc->facts&&!mul->right->facts&&!cast->facts&&!load->facts&&!tail->facts&&
            expected_param_name(transform_name(cast->type),h->parameters[1]->name);
        const Query q{};
        if(!query_node(q,less,ExprKind::Binary,A::Bool,A::Bool)||
           !query_name(q,less->left,i,A::Size,A::Size)||!query_name(q,less->right,size,A::Size,A::Size)||
           !query_node(q,inc,ExprKind::Unary,A::Size,A::None)||!query_name(q,inc->operand,i,A::Size,A::None)||
           !query_name(q,set->left,acc,A::Size,A::None)||!query_node(q,mul,ExprKind::Binary,A::Size,A::Size)||
           !query_name(q,mul->left,acc,A::Size,A::Size)||!query_number(q,mul->right,fold_factor(mul->right),A::Size)||
           !query_name(q,load->index,i,A::Size,A::Size))return false;
        return fold_node(set,S::Count,V::LValue,nullptr,true)&&
            fold_node(sum,S::Count,V::PRValue,nullptr,true,S::Count,true)&&
            fold_node(cast,S::Byte,V::PRValue,nullptr,true,S::Count)&&
            fold_node(load,S::Char,V::LValue,nullptr,true,S::Byte)&&
            fold_node(load->base,S::Read,V::LValue,text,true,S::Read)&&
            fold_node(tail,S::Count,V::XValue,acc,false,S::Count,true);
    }
    bool fold_pattern(const TemplateDecl& t,const Scope* owner) {
        if(fold_.pattern||!tag_mode(owner)||t.kind!=DeclKind::Template||!t.declaration||
           t.declaration->kind!=DeclKind::Function||!t.parameters||t.parameters->parameters.size!=2||
           TemplateConstraint(t))return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        const auto* h=f?HeadOf(f):nullptr;
        if(!h||h->count!=2||h->trailing_pack!=2||!f->template_parameters||
           f->templ->trailing_result||f->templ->definition_type||f->demands||f->last_demand||
           !shape_pattern_head(t,h,f->template_parameters,owner,owner))return false;
        const ConstraintPredicate* predicate=nullptr;
        const auto* word=fold_header(d,f,owner,true);
        if(!word||!NativeStrictTemplateAudit::constraint(analyzer_,f,predicate)||predicate||
           !fold_body(f,h,word,false))return false;
        fold_.pattern=f;
        fold_.word=word;
        ++out_.lookup_identity_checks;
        return true;
    }
    static bool fold_argument(const TemplateArgument& a,bool byte) {
        const auto* t=a.type;
        return !a.pack&&!a.expression&&t&&selector_empty_declarator(t->declarator)&&
            t->specifiers.size==1+unsigned(byte)&&search_word(t->specifiers[unsigned(byte)],TokenKind::KW_CHAR)&&
            (!byte||search_word(t->specifiers[0],TokenKind::KW_UNSIGNED));
    }
    bool fold_wrapper(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        using A=QueryAtom;
        const auto* primary=fold_.pattern;
        if(!primary||fold_.wrapper||!f||f==primary||primary->owner!=owner||
           fold_header(d,f,owner,false)!=fold_.word||f->body->body->items.size!=1)return false;
        const auto* expr=inert_return(f->body->body->items[0]);
        const auto* target=writer_selected(expr);
        const auto* call=target?writer_call(expr,2,target):nullptr;
        if(!call||target->primary!=primary||PatternOf(target)||target->owner!=owner||
           target->name!=primary->name||target->definition_location!=primary->definition_location||
           HeadOf(target)||target->template_parameters||!ArgumentsOf(target)||
           target->parameters!=primary->parameters||
           !same_type(f->type,target->type)||!same_type(f->signature,target->signature)||
           target->body==primary->body||!fold_signature(target,fold_.word,false,true)||
           !fold_body(target,HeadOf(primary),fold_.word,true))return false;
        const auto* before=primary->scope->bindings;
        const auto* after=target->scope->bindings;
        if(before->name!=after->name||before->next->name!=after->next->name)return false;
        for(unsigned i=0;i!=3;++i) {
            const auto* p=primary->body->body->items[i];
            const auto* q=target->body->body->items[i];
            if(p==q||p->kind!=q->kind||p->location!=q->location)return false;
        }
        const auto* id=call->callee;
        const auto* n=expected_id(id);
        const auto* x=id->facts;
        const auto* a=f->scope->bindings;
        const Query q{};
        if(id->kind!=ExprKind::Id||id->adl_only||x->entity!=target||x->conversion||x->flags||
           x->category!=ValueCategory::LValue||!same_type(x->type,target->type)||
           !direct_namespace_qualification(n,owner,f->scope,id->location)||!invoke_component(n->last(),2)||
           n->last().identifier!=target->name||!fold_argument(n->last().arguments[0],false)||
           !fold_argument(n->last().arguments[1],true)||!query_node(q,expr,ExprKind::Call,A::Size,A::Size,true,target)||
           !query_name(q,call->arguments[0],a->entity,A::Read,A::Read,true)||
           !query_name(q,call->arguments[1],a->next->entity,A::Size,A::Size,true))return false;
        fold_.wrapper=f;
        fold_.concrete=target;
        fold_.call=expr;
        out_.lookup_identity_checks+=2;
        return true;
    }
    bool fold_related(const FunctionEntity* f) const {
        const auto* pattern=fold_.pattern;
        return pattern&&f&&(f==fold_.wrapper||f==pattern||f==fold_.concrete||f->primary==pattern||PatternOf(f)==pattern);
    }
    bool fold_instance(const SpecializationKey& key,const Entity* entity) {
        if(!fold_.pattern)return true;
        const bool match=entity->kind==EntityKind::Function&&fold_related(static_cast<const FunctionEntity*>(entity));
        if(key.primary!=fold_.pattern)return !match;
        if(!match||entity!=fold_.concrete||fold_.reconciled||key.count!=2||!key.arguments||
           key.arguments!=ArgumentsOf(fold_.concrete)||!search_type(key.arguments[0],SearchType::PlainChar)||
           !search_type(key.arguments[1],SearchType::Byte))return false;
        fold_.reconciled=true;
        return true;
    }
    bool fold_finish() {
        if(!fold_.pattern)return true;
        const auto* f=fold_.wrapper;
        const auto* g=fold_.concrete;
        const auto* edge=f?f->demands:nullptr;
        const auto* uses=analyzer_.native_function_uses();
        if(!fold_.reconciled||!g||!edge||f->last_demand!=edge||g->demand_node!=edge||edge->next||
           edge->function!=g||!edge->call||g->demands||g->last_demand||!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        bool observed=false;
        for(const auto& u:*uses) {
            if(!u.target)return false;
            if(!fold_related(u.target)&&!fold_related(u.caller))continue;
            if(observed||u.caller!=f||u.target!=g||u.expression!=fold_.call||!u.call)return false;
            observed=true;
        }
        if(!observed)return false;
        for(const auto* v:{f,g,fold_.pattern})
            if(definitions_.contains(v)||template_patterns_.contains(v)||v->used||v->definition_demanded!=(v==g)||
               v->odr_use_observations!=unsigned(v==g))return false;
        out_.dormant_text_fold={f,g};
        return true;
    }

// SPDX-License-Identifier: Apache-2.0
// A fixed block repeatedly delivered to a caller-owned sink. The template
// pattern and each actual instantiation are checked independently. There
// is no proof here for executing an arbitrary sink or writing a buffer.
    struct Writer {
        const FunctionEntity* length=nullptr;
        const FunctionEntity* tail=nullptr;
        std::string bytes;
    };
    std::unordered_map<const FunctionEntity*,Writer> writers_;
    ViewSet writer_instances_,writer_keys_;

    bool writer_type(const Scope* owner,const DeclSpecifier& s,bool size) {
        const auto* n=s.kind==DeclSpecKind::Name?s.name:nullptr;
        if(!plain_name(n)||n->qualified()||n->typename_keyword||!n->last().identifier)return false;
        const auto* id=n->last().identifier;
        const auto* a=graph_.names.find(owner,id);
        const auto* b=graph_.names.find(views_.primary->owner,id);
        if(!a||!b||a->value||a->functions||b->value||b->functions||!a->type||!b->type||
           a->type->kind!=BindingKind::TypeAlias||!a->type->introduced_by_using||a->type->hidden||
           a->type->entity!=b->type->entity||!same_type(a->type->type,b->type->type))return false;
        if(size)return b->type->introduced_by_using&&same_type(b->type->type,views_.width);
        return b->type==views_.entries[0].alias;
    }
    bool writer_literal(const Expr* e,std::string& text,bool typed) {
        if(!e||e->kind!=ExprKind::Literal||bool(e->facts)!=typed||e->adl_only)return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        if(l.bit_int||l.floating||l.imaginary||l.spelling.length>4096)return false;
        std::vector<uint64_t> scratch;
        StringLiteralFacts meta{};
        const auto units=ReadStringCodeUnits(l,scratch,&meta);
        if(!units||meta.suffix_length||meta.element!=FundamentalType::Char||meta.units!=units.size()||
           units.size()<2||units.size()>4097||units[units.size()-1])return false;
        for(unsigned i=0;i+1<units.size();++i) {
            if(!step(e->location)||!units[i]||units[i]>255)return false;
            text.push_back(static_cast<char>(units[i]));
        }
        if(!typed)return true;
        const auto* f=e->facts;
        const auto* cv=f->conversion;
        return !f->entity&&!f->flags&&f->category==ValueCategory::LValue&&
            checked_type(f->type)&&f->type->kind==TypeKind::Array&&f->type->bound==units.size()&&
            search_type(f->type->element,SearchType::Char)&&cv&&cv->form==ConversionForm::Standard&&
            cv->first==LvalueTransform::ArrayToPointer&&cv->second==ValueConversion::None&&
            !cv->argument&&!cv->after&&!cv->constructor&&!cv->ambiguous&&
            search_type(cv->target,SearchType::Read);
    }
    static bool writer_id(const Expr* e,const Entity* v,bool typed) {
        if(!v||!v->name||!e||e->kind!=ExprKind::Id||e->adl_only||!unqualified_id(e,v->name))return false;
        if(!typed)return !e->facts;
        return e->facts&&e->facts->entity==v&&e->facts->category==ValueCategory::LValue;
    }
    static const CallExpr* writer_call(const Expr* e,unsigned args,const FunctionEntity* target) {
        if(!e||e->kind!=ExprKind::Call||e->adl_only||e->explicit_c_extension||bool(e->facts)!=bool(target))
            return nullptr;
        const auto* call=static_cast<const CallExpr*>(e);
        if(!call->callee||call->arguments.size!=args||bool(call->callee->facts)!=bool(target))return nullptr;
        if(target&&(!(e->facts->flags&kDirectCall)||e->facts->entity!=target||
           (e->facts->flags&~uint32_t(kDirectCall|kOperatorCall|kImplicit|kDependentUse|kValueDependentUse))||
           e->facts->category!=ValueCategory::PRValue))return nullptr;
        return call;
    }
    bool writer_access(Writer& w,const Expr* e,const Entity* block,const Entity* n,bool typed) {
        const auto* f=typed&&e&&e->facts&&e->facts->entity&&e->facts->entity->kind==EntityKind::Function?
            static_cast<const FunctionEntity*>(e->facts->entity):nullptr;
        const auto* access=writer_call(e,n?2u:0u,f);
        if(!access||typed!=bool(f)||access->callee->kind!=ExprKind::Member)return false;
        const auto& member=static_cast<const MemberExpr&>(*access->callee);
        if(member.op!=TokenKind::OP_DOT||!writer_id(member.base,block,typed)||!plain_name(member.member)||
           member.member->qualified()||member.member->typename_keyword)return false;
        if(n&&(!writer_id(access->arguments[1],n,typed)||
           !access->arguments[0]||access->arguments[0]->kind!=ExprKind::Literal||
           !expected_literal(access->arguments[0],"0")||bool(access->arguments[0]->facts)!=typed))return false;
        auto& expected=n?w.tail:w.length;
        const auto* e0=graph_.names.find(views_.pattern->scope,member.member->last().identifier);
        const auto* target=e0&&e0->functions&&!e0->functions->next?function(e0->functions->binding):nullptr;
        if(!target||!target->has_implicit_object()||target->is_operator||target->constructor||
           target->owner!=views_.pattern->scope||target->type->function_cv!=kConst||
           target->type->param_count!=(n?2u:0u)||view_type(target->type->element)!=(n?VA::View:VA::Size)||
           (n&&(view_type(target->type->params[0])!=VA::Size||view_type(target->type->params[1])!=VA::Size))||
           (expected&&expected!=target))return false;
        if(!n&&(!target->body||!target->body->body||target->body->body->items.size!=1||
           !iterator_id(inert_return(target->body->body->items[0]),views_.count->name)))return false;
        if(!typed)expected=target;
        else if(expected!=PatternOf(f)||access->callee->facts->entity!=f||
                !same_type(f->type->element,e->facts->type)||f->owner!=views_.entries[0].instance->scope)
            return false;
        return true;
    }
    bool writer_pattern(Writer& w,const FunctionEntity* f,const FunctionEntity* sink) {
        using K=TokenKind;
        const bool typed=sink!=nullptr;
        const auto* t=f->type;
        if(!f->defined||!f->is_inline||!f->is_constexpr||f->is_consteval||f->nothrow||f->noexcept_pending||
           f->is_static||f->is_operator||f->member||f->is_virtual||f->internal_linkage||f->c_linkage||
           f->overloadable||f->unavailable||f->always_inline||f->gnu_inline||f->used||f->contracts||
           f->default_arguments||f->deleted||f->noreturn||f->explicit_specialization||f->extern_instantiation||
           f->explicit_instantiation||!explicit_abi_supported(f)||!f->body||!f->body->body||f->body->reserved_call||
           f->body->try_block||f->body->ctor_initializer||f->body->body->items.size!=3||
           !f->scope||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||f->scope->directives||
           !checked_type(t)||t->kind!=TypeKind::Function||t->cv||t->function_cv||t->variadic||
           !checked_type(t->element)||!IsVoid(t->element)||t->element->cv||t->param_count!=2||!t->params||
           !checked_type(t->params[0])||t->params[0]->kind!=TypeKind::LValueReference||
           !same_type(t->params[1],views_.width))return false;
        const auto* a=f->scope->bindings;
        const auto* b=a?a->next:nullptr;
        if(!b||b->next||!exchange_parameter(f->scope,a,a->name,t->params[0])||
           !exchange_parameter(f->scope,b,b->name,t->params[1]))return false;
        const auto* out=a->entity;
        const auto* n=b->entity;
        const auto& items=f->body->body->items;
        const auto* d=iterator_declaration(items[0],DeclKind::Simple);
        if(!d||!items[1]||items[1]->kind!=StmtKind::While||!items[2]||
           items[0]->selection_init||items[1]->selection_init||items[2]->selection_init)return false;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.attributes||s.decomposition||s.specifiers.size!=2||s.declarators.size!=1||
           !search_word(s.specifiers[0],K::KW_CONSTEXPR)||!writer_type(f->owner,s.specifiers[1],false))return false;
        const auto& x=s.declarators[0];
        const auto* var=x.declared;
        const auto* v=var&&var->entity&&var->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(var->entity):nullptr;
        if(!v||!v->name||v->name==out->name||v->name==n->name||!v->owner||v->owner->kind!=ScopeKind::Block||
           !enclosing_scope(f->scope,v->owner)||var->declared_in!=v->owner||var->kind!=BindingKind::Variable||
           !probe_name(x.declarator,var,v->owner,false)||!v->is_constexpr||v->is_static||v->is_thread_local||
           v->is_extern||v->member||v->alignment_request||v->is_mutable||v->structured_binding||
           !v->type||v->type->cv!=kConst||!same_type(v->type->unqualified,views_.entries[0].instance->type)||
           !x.initializer||x.initializer->kind!=InitializerKind::Assign||!x.initializer->arguments.empty())return false;
        std::string bytes;
        if(!writer_literal(x.initializer->expression,bytes,typed))return false;
        if(!typed)w.bytes=std::move(bytes);
        else if(w.bytes!=bytes)return false;
        const auto& loop=static_cast<const ConditionalLoopStmt&>(*items[1]);
        const auto* cond=expected_binary(loop.condition.expression,K::OP_GE);
        const auto* body=search_block(loop.body,2);
        const auto* branch=search_if(items[2]);
        if(!body||!cond||cond->alternative||loop.condition.declaration||!branch||
           bool(cond->facts)!=typed||!writer_id(cond->left,n,typed)||!writer_access(w,cond->right,v,nullptr,typed)||
           !writer_id(branch->condition.expression,n,typed))return false;
        const auto* emit=writer_call(search_expr(body->items[0]),1,sink);
        const auto* dec=expected_binary(search_expr(body->items[1]),K::OP_MINUSASS,ExprKind::Assign);
        const auto* tail=writer_call(search_expr(branch->then_branch),1,sink);
        if(!emit||!dec||dec->alternative||bool(dec->facts)!=typed||!writer_id(dec->left,n,typed)||
           !writer_access(w,dec->right,v,nullptr,typed)||!writer_id(emit->callee,out,typed)||
           !writer_id(emit->arguments[0],v,typed)||!tail||!writer_id(tail->callee,out,typed)||
           !writer_access(w,tail->arguments[0],v,n,typed))return false;
        if(!typed)return true;
        if(v->constant!=ConstantState::Object)return false;
        // This is a read of the existing published object, never a
        // request for the evaluator to form a new specialization.
        const auto* c=views_.entries[0].instance;
        const auto* value=analyzer_.evaluated_value(v);
        if(!value||value->kind!=ValueKind::Class||!same_type(value->type,c->type)||
           value->count!=2||value->extra||!value->elements)return false;
        const auto& data=value->elements[0];
        const auto& size=value->elements[1];
        if(data.kind!=ValueKind::Pointer||data.root!=RootKind::Literal||data.address.entity!=x.initializer->expression||
           data.address.offset||(data.flags&(kPastEnd|kInvalidView|kMutableSubobject))||data.high||
           !search_type(data.type,SearchType::Read)||size.kind!=ValueKind::Integer||
           !same_type(size.type,views_.width)||size.bits!=w.bytes.size())return false;
        ++out_.constant_value_checks;
        const auto* copy=emit->arguments[0]->facts->conversion;
        return v->constructor&&PatternOf(v->constructor)==view_constructor_pattern(2)&&
            copy&&copy->constructor&&copy->constructor==c->copy_constructor&&copy->initialization&&
            !copy->after&&!copy->ambiguous&&same_type(copy->target,c->type);
    }
    bool writer_template(const TemplateDecl& t,const Scope* owner) {
        using K=TokenKind;
        if(!views_.entries[0].alias||!views_.pattern||!t.declaration||t.declaration->kind!=DeclKind::Function||
           !owner||owner==graph_.global||owner->kind!=ScopeKind::Namespace||owner->directives||summaries_||
           grouped_observation_||allocation_role_||analyzer_.c_source()||writers_.size()>=32)return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        if(!f||d.attributes||d.specifiers.size!=2||!search_word(d.specifiers[0],K::KW_CONSTEXPR)||
           !search_word(d.specifiers[1],K::KW_VOID)||!probe_name(d.declarator,d.declared,owner,true)||
           !f->templated||!f->templ||f->owner!=owner||f->definition_location!=d.location+1||
           !probe_head(t,HeadOf(f),f->template_parameters,owner)||f->templ->trailing_result||
           f->templ->definition_type||f->body!=&d.body||f->definition_demanded||f->demand_node||
           f->odr_use_observations||f->demands||f->last_demand||f->instantiated||f->primary||
           f->instantiation!=FactState::NotStarted||f->constraint_predicate||PatternOf(f)||ArgumentsOf(f)||
           !f->scope||f->scope->parent!=f->template_parameters||!f->parameters||
           f->parameters->ellipsis||f->parameters->has_defaults||f->parameters->parameters.size!=2)return false;
        const auto& clause=d.declarator->suffixes[0];
        const auto* p=HeadOf(f)->parameters[0];
        const auto* one=f->parameters->parameters[0];
        const auto* two=f->parameters->parameters[1];
        const auto* e=graph_.names.find(owner,f->name);
        const ConstraintPredicate* constraint=nullptr;
        if(clause.kind!=DeclaratorSuffixKind::Function||!clause.qualifiers.empty()||clause.parameters!=f->parameters||
           !e||e->value!=d.declared||!e->functions||e->functions->next||e->functions->binding!=d.declared||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,constraint)||constraint||
           !one||!two||one->default_argument||two->default_argument||one->explicit_object||two->explicit_object||
           one->specifiers.size!=1||two->specifiers.size!=1||!view_named(one->specifiers[0],p->name)||
           !cast_reference_declarator(one->declarator,K::OP_AMP,false,false)||
           !writer_type(owner,two->specifiers[0],true)||!search_scalar_declarator(two->declarator))return false;
        Writer recipe;
        if(!writer_pattern(recipe,f,nullptr)||!same_type(f->type->params[0]->element,p->type)||
           !expected_param_name(one->declarator->name,f->scope->bindings->name)||
           !expected_param_name(two->declarator->name,f->scope->bindings->next->name))return false;
        return writers_.emplace(f,std::move(recipe)).second;
    }
    static const FunctionEntity* writer_selected(const Expr* e) {
        return e&&e->facts&&e->facts->entity&&e->facts->entity->kind==EntityKind::Function?
            static_cast<const FunctionEntity*>(e->facts->entity):nullptr;
    }
    static const UnaryExpr* writer_unary(const Expr* e,TokenKind op,bool post=false,uint32_t dependence=0) {
        // Desugaring an instantiated range marks the hidden iterator
        // operations with the dependence of the original range object.
        if(!e||e->kind!=(post?ExprKind::Postfix:ExprKind::Unary)||!e->facts||e->facts->entity||
           (e->facts->flags&~uint32_t(kImplicit))!=dependence)return nullptr;
        const auto* a=static_cast<const UnaryExpr*>(e);
        return a->op==op&&!a->alternative&&a->operand?a:nullptr;
    }
    static bool writer_scalar(const Expr* e,LvalueTransform first=LvalueTransform::None) {
        const auto* cv=e&&e->facts?e->facts->conversion:nullptr;
        return cv&&cv->form==ConversionForm::Standard&&cv->first==first&&cv->second==ValueConversion::None&&
            !cv->qualification&&!cv->ambiguous&&!cv->argument&&!cv->constructor&&!cv->after&&
            cv->rank==ConversionRank::Exact;
    }
    // Analyzer::implicit_variable gives the two hidden iterators
    // separate lookup and storage names. Bind each use to the actual
    // entity, including those in the desugared loop condition.
    const VariableEntity* writer_variable(const InitDeclarator* x,bool hidden=false) {
        const auto* b=x?x->declared:nullptr;
        if(!b||b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
           b->introduced_by_using||b->hidden||b->invisible||!b->name||!b->entity->name||
           hidden==(b->name==b->entity->name)||hidden!=(x->declarator==nullptr)||
           !same_type(b->type,b->entity->type)||!b->declared_in||b->declared_in->kind!=ScopeKind::Block||
           b->entity->owner!=b->declared_in||!x->initializer||x->initializer->kind!=InitializerKind::Assign||
           !x->initializer->arguments.empty()||!x->initializer->expression)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        return !v->is_static&&!v->is_extern&&!v->is_thread_local&&!v->member&&!v->is_mutable&&
            !v->is_constexpr&&!v->alignment_request&&!v->structured_binding&&!v->constructor&&!v->c_scope_cleanup?v:nullptr;
    }
    bool writer_endpoint(const InitDeclarator* x,const Entity* param,const FunctionEntity*& endpoint) {
        const auto* p=writer_variable(x,true);
        if(!p||!search_type(p->type,SearchType::Read))return false;
        const auto* e=x->initializer->expression;
        const auto* g=writer_selected(e);
        const auto* call=writer_call(e,0,g);
        if(!g||!call||g->owner!=views_.entries[0].instance->scope||!PatternOf(g)||
           !g->has_implicit_object()||g->is_operator||!g->type||g->type->kind!=TypeKind::Function||
           g->type->function_cv!=kConst||g->type->param_count||!same_type(g->type->element,p->type)||
           !same_type(e->facts->type,p->type)||!writer_scalar(e)||call->callee->kind!=ExprKind::Member||
           call->callee->facts->entity!=g)return false;
        const auto& m=static_cast<const MemberExpr&>(*call->callee);
        if(m.op!=TokenKind::OP_DOT||!writer_id(m.base,param,true))return false;
        endpoint=g;
        return true;
    }
    bool writer_range(const RangeForStmt& loop,const Entity* source,const Entity* dst,
                      const FunctionEntity*& first,const FunctionEntity*& last,bool projected=false) {
        using K=TokenKind;
        using S=SearchType;
        const auto* x=loop.facts;
        if(!x||loop.selection_init||loop.array_decomposition_by_value||loop.specifiers.size!=1||
           !search_word(loop.specifiers[0],K::KW_CHAR)||!search_scalar_declarator(loop.declarator)||
           !writer_id(loop.range,source,true)||x->range||!writer_endpoint(x->begin,source,first)||
           !writer_endpoint(x->end,source,last)||first==last)return false;
        const auto* begin=x->begin->declared->entity;
        const auto* end=x->end->declared->entity;
        const auto* item=writer_variable(&x->declaration);
        const uint32_t dependence=projected?kValueDependentUse|kDependentUse:0u;
        const auto* increment=writer_unary(x->increment,K::OP_INC,false,dependence);
        const auto* test=expected_binary(x->condition,K::OP_NE);
        if(!test||test->alternative||!test->facts||test->facts->entity||!search_type(test->facts->type,S::Bool)||
           !writer_id(test->left,begin,true)||!writer_id(test->right,end,true)||
           !increment||!writer_id(increment->operand,begin,true)||!item||
           !expected_param_name(loop.declarator->name,item->name)||!search_type(item->type,S::PlainChar))return false;
        const auto* load=writer_unary(x->declaration.initializer->expression,K::OP_STAR,false,dependence);
        const auto* assign=expected_binary(search_expr(loop.body),K::OP_ASS,ExprKind::Assign);
        if(!load||!search_type(load->facts->type,S::Char)||!writer_id(load->operand,begin,true)||
           !assign||assign->alternative||!assign->facts||assign->facts->flags||assign->facts->entity||
           !search_type(assign->facts->type,S::PlainChar)||!writer_id(assign->right,item,true)||
           !writer_scalar(assign->right,LvalueTransform::LvalueToRvalue))return false;
        const auto* store=writer_unary(assign->left,K::OP_STAR);
        const auto* next=store?writer_unary(store->operand,K::OP_INC,true):nullptr;
        return next&&search_type(store->facts->type,S::PlainChar)&&search_type(next->facts->type,S::Mutable)&&
            writer_id(next->operand,dst,true)&&same_type(dst->type,next->operand->facts->type);
    }
    // The callback has a single mutable cursor captured by reference.
    // Match the range-for expansion identities as well as the written
    // assignment. No conversion to a function pointer may exist.
    const FunctionEntity* writer_sink(const InitDeclarator& binding,const VariableEntity* local,
                                     const Entity* cursor,bool projected=false) {
        using K=TokenKind;
        const auto* init=binding.initializer->expression;
        if(!init->facts||init->kind!=ExprKind::Lambda||local->type->kind!=TypeKind::Class||local->type->cv||
           !same_type(init->facts->type,local->type)||init->facts->conversion)return nullptr;
        const auto& lambda=static_cast<const LambdaExpr&>(*init);
        const auto* cls=ClassOf(local->type);
        const auto* closure=graph_.closure_facts(cls);
        if(!cls||!cls->scope||!cls->complete||cls->member_count!=1||!cls->members||cls->bases||cls->dynamic||
           cls->polymorphic||cls->may_alias||cls->alignment_request||cls->owner!=local->owner||
           !closure||!closure->call||closure->this_member||closure->this_constructor||closure->conversion||
           closure->invoker||closure->capture_count!=1||!closure->captures||!lambda.has_default||
           lambda.capture_default!=K::OP_AMP||!lambda.has_declarator||!lambda.captures.empty()||
           lambda.is_mutable||lambda.is_constexpr||lambda.is_consteval||lambda.has_noexcept||lambda.has_throw||
           lambda.explicit_template_parameter_count||lambda.template_parameters||lambda.trailing||
           lambda.attributes||lambda.constraints||!lambda.parameters||lambda.parameters->parameters.size!=1||
           lambda.parameters->has_defaults||lambda.parameters->ellipsis||!lambda.body||lambda.body->items.size!=1)
            return nullptr;
        const auto& capture=closure->captures[0];
        if(capture.entity!=cursor||capture.constructor||capture.initializer||!capture.member||
           cls->members->variable!=capture.member||capture.member->owner!=cls->scope||!capture.member->type||
           capture.member->type->kind!=TypeKind::LValueReference||
           !same_type(capture.member->type->element,cursor->type))return nullptr;
        const auto* f=closure->call;
        const auto* t=f->type;
        if(f->owner!=cls->scope||!f->defined||!f->is_inline||!f->has_implicit_object()||!f->is_operator||
           f->used||f->is_virtual||f->templated||f->deleted||f->is_consteval||f->contracts||
           f->default_arguments||!f->scope||f->scope->entity!=f||!f->body||f->body->body!=lambda.body||
           !explicit_abi_supported(f)||!checked_type(t)||t->kind!=TypeKind::Function||t->function_cv!=kConst||
           t->param_count!=1||t->variadic||!t->params||!IsVoid(t->element)||
           !same_type(t->params[0],views_.entries[0].instance->type))return nullptr;
        const auto* p=lambda.parameters->parameters[0];
        const auto* b=f->scope->bindings;
        const auto* loop=lambda.body->items[0];
        if(!p||p->explicit_object||p->default_argument||p->specifiers.size!=1||!b||b->next||
           !exchange_parameter(f->scope,b,b->name,t->params[0])||!search_scalar_declarator(p->declarator)||
           !expected_param_name(p->declarator->name,b->name)||!view_spelling(f->scope,p->specifiers[0],t->params[0],false)||
           !loop||loop->kind!=StmtKind::RangeFor)return nullptr;
        const FunctionEntity *first=nullptr,*last=nullptr;
        if(!writer_range(static_cast<const RangeForStmt&>(*loop),b->entity,cursor,first,last,projected))return nullptr;
        auto& edges=view_inputs_[f];
        edges.push_back({first,ViewOp::Exact});
        edges.push_back({last,ViewOp::Exact});
        return f;
    }
    bool writer_enroll(const FunctionEntity* target,const FunctionEntity* sink,const Type* arg) {
        const auto* parent=target->primary;
        const auto it=writers_.find(parent);
        if(!sink||it==writers_.end()||target->templated||!target->instantiated||!target->definition_demanded||
           target->instantiation!=FactState::Done||target->definition_location!=parent->definition_location||
           target->owner!=parent->owner||target->name!=parent->name||target->parameters!=parent->parameters||
           !target->body||target->body->body==parent->body->body||
           !ArgumentsOf(target)||!same_type(ArgumentsOf(target)[0],arg)||
           !writer_pattern(it->second,target,sink)||!same_type(target->type->params[0]->element,arg)||
           !writer_instances_.insert(target).second)return false;
        auto& edges=view_inputs_[target];
        const auto& w=it->second;
        edges.push_back({view_constructor_pattern(2)});
        edges.push_back({w.length});
        edges.push_back({views_.entries[0].instance->copy_constructor,ViewOp::Exact});
        edges.push_back({sink,ViewOp::Exact});
        edges.push_back({w.length});
        edges.push_back({w.tail});
        edges.push_back({sink,ViewOp::Exact});
        return true;
    }
    bool writer_root(const FunctionDecl& d,const FunctionEntity* f,const Scope* scope) {
        using K=TokenKind;
        if(writers_.empty()||view_roots_.size()>=64||!f||scope==graph_.global||
           !dormant_query_declaration(d,f,scope)||f->odr_use_observations||f->demand_node||f->definition_demanded||
           d.specifiers.size!=2||!search_word(d.specifiers[0],K::KW_INLINE)||!search_word(d.specifiers[1],K::KW_VOID)||
           !d.declarator->pointers.empty()||d.body.body->items.size!=2||f->type->param_count!=2||
           !IsVoid(f->type->element)||!search_type(f->type->params[0],SearchType::Mutable)||
           !checked_type(f->type->params[1]))return false;
        const bool emitter=f->type->params[1]->kind==TypeKind::LValueReference;
        const auto* a=f->scope->bindings;
        const auto* b=a?a->next:nullptr;
        const auto* cursor=f->parameters->parameters[0];
        const auto* count=f->parameters->parameters[1];
        if(!b||b->next||!cursor||!count||cursor->default_argument||count->default_argument||
           cursor->explicit_object||count->explicit_object||cursor->specifiers.size!=1||
           !search_word(cursor->specifiers[0],K::KW_CHAR)||
           !cast_reference_declarator(cursor->declarator,K::OP_STAR,false,false)||!count->declarator||
           !expected_param_name(cursor->declarator->name,a->name)||!expected_param_name(count->declarator->name,b->name)||
           !exchange_parameter(f->scope,a,a->name,f->type->params[0])||
           !exchange_parameter(f->scope,b,b->name,f->type->params[1]))return false;
        const auto* local=iterator_declaration(d.body.body->items[0],DeclKind::Simple);
        if(!local)return false;
        const auto& s=static_cast<const SimpleDecl&>(*local);
        if(s.attributes||s.decomposition||s.declarators.size!=1||s.specifiers.size!=1||
           !search_word(s.specifiers[0],K::KW_AUTO))return false;
        const auto& x=s.declarators[0];
        const auto* sink=writer_variable(&x);
        const auto* expr=search_expr(d.body.body->items[1]);
        const auto* target=writer_selected(expr);
        const auto* call=writer_call(expr,emitter?1:2,target);
        if(!sink||!target||!call||!writer_id(call->arguments[0],sink,true)||
           !probe_name(x.declarator,x.declared,sink->owner,false)||!enclosing_scope(f->scope,sink->owner)||
           call->callee->facts->entity!=target||!explicit_abi_supported(target))return false;
        if(emitter) {
            if(!emit_projection(f,b,*call,target))return false;
        } else {
            const auto* name=expected_id(call->callee);
            if(!name||!plain_name(name)||name->last().identifier!=target->name||
               name->components.size>5||name->components.size<2||call->callee->facts->conversion||
               !element_namespace(sink->owner,name,target->owner,name->components.size-1)||
               !same_type(f->type->params[1],views_.width)||count->specifiers.size!=1||
               !unit_size_name(count->specifiers[0],scope,b->type)||!search_scalar_declarator(count->declarator)||
               !writer_id(call->arguments[1],b->entity,true)||
               !writer_scalar(call->arguments[1],LvalueTransform::LvalueToRvalue))return false;
        }
        const auto* callback=writer_sink(x,sink,a->entity);
        return callback&&(emitter?emit_enroll(target,callback,sink->type):writer_enroll(target,callback,sink->type))&&
            view_roots_.emplace(f,target).second;
    }
    bool emitter_member(const FunctionEntity* f) const {
        return f&&emit_.pattern&&(f==emit_.pattern||(formatting_.primary&&PatternOf(f)==emit_.pattern));
    }
    bool writer_instance(const SpecializationKey& k,const Entity* e) {
        if(!formatter_key(k,e))return false;
        if(writers_.empty()||!k.primary||k.primary->kind!=EntityKind::Function||
           (!writers_.contains(static_cast<const FunctionEntity*>(k.primary))&&
            !emitter_member(static_cast<const FunctionEntity*>(k.primary))))return true;
        if(!e||e->kind!=EntityKind::Function)return false;
        const auto* f=static_cast<const FunctionEntity*>(e);
        return (writer_instances_.contains(f)||emit_instances_.contains(f))&&f->primary==k.primary&&k.count==1&&
            ArgumentsOf(f)==k.arguments&&writer_keys_.insert(f).second;
    }

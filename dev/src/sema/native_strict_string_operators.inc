// SPDX-License-Identifier: Apache-2.0
// Dormant narrow-string namespace operations. No lookup by spelling and
// no blanket admission of the overload set: each body, both types and
// each pre-deduplication use must agree with the selected class members.
    struct StringOperators {
        enum Row : unsigned {
            Swap, Less, ThreeWay, LessRight, LessLeft, Greater, LessEqual, GreaterEqual,
            Add, AddRight, AddLeft, AddCharRight, AddCharLeft, Count
        };
        const FunctionEntity* roots[Count]{};
        const FunctionEntity* patterns[6]{};
        const ClassEntity* dependent=nullptr;
        std::unordered_set<const Entity*> constraints;
        std::vector<Analyzer::NativeFunctionUse> edges;
        unsigned next=0,templates=0;
        bool observed_key=false,finished=false;
    } string_operators_;
    bool string_operator_member(const FunctionEntity* f) const {
        if(!f)return false;
        for(auto* g:string_operators_.roots)if(g==f)return true;
        for(auto* g:string_operators_.patterns)if(g==f)return true;
        return false;
    }
    bool string_operator_observed(const Analyzer::NativeFunctionUse& edge) const {
        for(const auto& known:string_operators_.edges)if(render_same(known,edge))return true;
        return false;
    }
    unsigned string_operator_calls(const FunctionEntity* target) const {
        unsigned count=0;
        for(const auto& edge:string_operators_.edges)if(edge.target==target)++count;
        return count;
    }
    bool string_operator_edge(const FunctionEntity* src,const FunctionEntity* dst,const Expr* syntax) {
        // Sema records the CallExpr only for explicit calls. An implicit
        // operator or constructor is checked at its actual typed operand
        // first. No such pair of functions may have two unlocated calls.
        if(!src||!dst||dst->deleted||dst->is_virtual||dst->used||dst->contracts||
           !dst->odr_use_observations||dst->odr_use_observations==UINT8_MAX||
           string_operators_.finished||string_operators_.edges.size()>=21)return false;
        if(dst->constructor) {
            if(syntax)return false;
        }else if(!syntax||writer_selected(syntax)!=dst||
            syntax->facts->flags!=(dst->is_operator?uint32_t(kDirectCall|kOperatorCall):uint32_t(kDirectCall)))
            return false;
        const Analyzer::NativeFunctionUse edge{src,dst,true,dst->is_operator?nullptr:syntax};
        if(string_operator_observed(edge))return false;
        string_operators_.edges.push_back(edge);
        return true;
    }
    bool str_op_signature(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner,
                          TokenKind token,bool nothrow,bool pattern) {
        const auto* b=d.declared;
        const auto* q=d.declarator;
        if(!f||!owner||!b||!q||q->attributes||q->abstract||q->nested||q->pack!=PackPosition::None||
           q->c_prototype_star||q->c_nested_type_attributes||!q->pointers.empty()||q->suffixes.size!=1||
           !q->name||q->name->global||q->name->components.size!=1||q->name->typename_keyword||
           q->name->dependent_qualifier||d.attributes||!binding_identity(b)||b->kind!=BindingKind::Function||
           b->declared_in!=owner||b->entity!=f||!b->name||b->name!=f->name||b->hidden||b->invisible||
           b->introduced_by_using||b->ordinal!=f->definition_ordinal||!isolated_at(owner,b->ordinal)||
           f->definition_location!=d.location+1||f->owner!=owner||!f->defined||!f->is_inline||f->inline_member||
           f->member||f->is_static||f->nothrow!=nothrow||f->noexcept_pending||f->is_constexpr||f->is_consteval||
           f->internal_linkage||f->c_linkage||f->implicit||f->explicit_object||f->constructor||f->destructor||
           f->is_virtual||f->used||f->defaulted||f->deleted||f->always_inline||f->gnu_inline||f->naked||
           f->noreturn||f->unavailable||f->overloadable||f->explicit_instantiation||f->explicit_specialization||
           f->extern_instantiation||f->default_arguments||f->contracts||f->constraint_predicate||
           f->unanalyzed_body||f->primary||f->instantiated||f->templated!=pattern||f->definition_demanded||
           bool(f->template_parameters)!=pattern||bool(HeadOf(f))!=pattern||PatternOf(f)||ArgumentsOf(f)||
           f->befriending||f->denotes||f->demands||f->last_demand||!f->scope||f->scope->directives||
           f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||
           f->scope->parent!=(pattern?f->template_parameters:owner)||!f->body||!d.body.body||
           f->body->body!=d.body.body||d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||
           graph_.symbol_attributes(f)||graph_.asm_label(f)||!explicit_abi_supported(f)||
           !f->parameters||f->parameters->ellipsis||f->parameters->has_defaults||
           f->parameters->parameters.size!=2||!checked_type(f->type)||!same_type(f->type,b->type)||
           f->type->kind!=TypeKind::Function||!f->type->params||f->type->param_count!=2||
           f->type->variadic||f->type->function_cv||!checked_type(f->type->element))return false;
        const auto& n=q->name->last();
        if(f->is_operator) {
            if(n.kind!=NameComponentKind::Operator||n.template_keyword||n.has_arguments||n.array_form||
               n.alternative||n.expanded||!n.arguments.empty()||n.op!=token||f->operator_token!=token)return false;
        }else if(pattern||!probe_name(q,b,owner,true))return false;
        const auto& suffix=q->suffixes[0];
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||
           RequiresClause(&suffix)||suffix.qualifiers.size!=unsigned(nothrow))return false;
        if(nothrow&&(suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||
           suffix.qualifiers[0].has_operand||suffix.qualifiers[0].noexcept_operand))return false;
        const auto* block=f->scope->children;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->next_sibling||
           block->children||block->directives)return false;
        const auto* entry=graph_.names.find(owner,b->name);
        bool bound=false;
        for(auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            if(!step(d.location))return false;
            if(node->binding==b) {
                if(bound)return false;
                bound=true;
            }
        }
        return bound;
    }
    enum class StrOpArg { Ref, ConstRef, Pointer, Value, Char };
    bool str_op_specialization(const Name* name,const FunctionEntity* f) {
        const auto* cls=text_owner_.primary;
        if(!name||name->global||name->typename_keyword||name->dependent_qualifier||name->components.size!=1||
           !invoke_component(name->last(),3)||!cls||!invoke_tag(cls,f->owner,name->last())||
           !element_lookup(f->template_parameters,f->owner,cls->name,name->location,HeadOf(f)->ordinal))return false;
        for(unsigned i=0;i<3;++i)
            if(!selector_written_type_arg(name->last().arguments[i],HeadOf(f)->parameters[i]->name))return false;
        return true;
    }
    bool str_op_argument(const FunctionEntity* f,unsigned i,StrOpArg kind) {
        using K=TokenKind;using A=StrOpArg;
        const auto* p=f->parameters->parameters[i];
        const auto* t=f->type->params[i];
        const auto* b=f->scope->bindings;
        if(i&&b)b=b->next;
        if(!p||!p->declarator||p->explicit_object||p->default_argument||!b||!b->name||(i&&b->next)||
           !exchange_parameter(f->scope,b,b->name,t)||!expected_param_name(p->declarator->name,b->name)||
           !checked_type(t)||t->cv)return false;
        const bool ptr=kind==A::Pointer,qualified=ptr||kind==A::ConstRef;
        const auto& spec=p->specifiers;
        if(spec.size!=1u+qualified||(qualified&&!search_word(spec[0],K::KW_CONST)))return false;
        if(kind==A::Value||kind==A::Char) {
            if(f->templated||!probe_name(p->declarator,b,f->scope,false))return false;
            if(kind==A::Char)return search_word(spec[0],K::KW_CHAR)&&search_type(t,SearchType::PlainChar);
        }else {
            if(!cast_reference_declarator(p->declarator,ptr?K::OP_STAR:K::OP_AMP,false,false)||
               t->kind!=(ptr?TypeKind::Pointer:TypeKind::LValueReference)||!checked_type(t->element)||
               t->element->cv!=(qualified?kConst:0))return false;
            t=t->element->unqualified;
        }
        const auto& id=spec[qualified];
        if(!f->templated) {
            if(ptr)return search_word(id,K::KW_CHAR)&&search_type(t,SearchType::PlainChar);
            return id.kind==DeclSpecKind::Name&&expected_param_name(id.name,text_owner_.alias->name)&&
                same_type(t,text_owner_.narrow->type);
        }
        if(id.kind!=DeclSpecKind::Name)return false;
        const auto* h=HeadOf(f);
        if(ptr)return expected_param_name(id.name,h->parameters[0]->name)&&same_type(t,h->parameters[0]->type);
        if(!str_op_specialization(id.name,f)||!t||t->kind!=TypeKind::Class)return false;
        auto& ops=string_operators_;
        const auto* cls=ClassOf(t);
        const auto* k=cls?cls->templ:nullptr;
        if(!k||!k->dependent||k->pattern!=text_owner_.primary||!k->arguments||k->argument_count!=3||
           (ops.dependent?ops.dependent!=cls:k->specialization_location!=id.name->last().location))return false;
        for(unsigned j=0;j<3;++j)
            if(k->arguments[j]!=h->parameters[j]->type->canonical)return false;
        ops.dependent=cls;
        return true;
    }
    bool str_op_constraint(const TemplateDecl& t,const FunctionEntity* f) {
        const auto* h=HeadOf(f);
        const auto* scope=f->template_parameters;
        const auto* e=TemplateConstraint(t);
        const ConstraintPredicate* predicate=nullptr;
        if(!h||h->count!=3||h->trailing_pack!=3||!h->parameters||!h->ordinal||
           !t.parameters||t.parameters->parameters.size!=3||h->ordinal+1!=f->definition_ordinal||
           !scope||scope->parent!=f->owner||scope->directives||f->templ->definition_type||
           f->templ->trailing_result||!alloc_quiet(f)||!e||e->facts||e->kind!=ExprKind::BuiltinTrait||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,predicate)||!predicate||
           predicate->head!=h||predicate->parameters!=scope||predicate->definition!=e||
           predicate->type_constraint_count||predicate->trailing||
           predicate->normalization_state!=FactState::NotStarted||predicate->normalized)return false;
        for(unsigned i=0;i<3;++i) {
            const auto* w=t.parameters->parameters[i];
            const auto* p=h->parameters[i];
            if(!selector_type_head(w,p,scope,i,false,h->defaults?h->defaults[i]:nullptr,
               h->default_values?h->default_values[i]:nullptr)||w->parameters||w->declarator||
               !w->specifiers.empty()||p->owner!=scope||p->depth)return false;
        }
        const auto& trait=static_cast<const BuiltinTraitExpr&>(*e);
        const auto* b=text_owner_.alias;
        if(trait.trait!=GnuTrait::IsSame||trait.types.size!=2||trait.operand||
           !str_op_specialization(invocation_name(trait.types[0]),f)||
           !expected_param_name(invocation_name(trait.types[1]),b->name)||
           !element_lookup(scope,f->owner,b->name,e->location,h->ordinal))return false;
        return string_operators_.constraints.insert(predicate).second;
    }
    static const BinaryExpr* str_op_binary(const Expr* e,TokenKind op,ExprKind kind=ExprKind::Binary) {
        if(!e||e->kind!=kind||e->adl_only||e->explicit_c_extension)return nullptr;
        const auto* b=static_cast<const BinaryExpr*>(e);
        return b->op==op&&!b->alternative&&b->left&&b->right?b:nullptr;
    }
    static const ParenExpr* str_op_not(const Expr* e) {
        if(!e||e->kind!=ExprKind::Unary||e->adl_only||e->explicit_c_extension)return nullptr;
        const auto& x=static_cast<const UnaryExpr&>(*e);
        if(x.op!=TokenKind::OP_LNOT||x.alternative||!x.operand||x.operand->kind!=ExprKind::Paren)return nullptr;
        return static_cast<const ParenExpr*>(x.operand);
    }
    bool str_op_dependent_body(const FunctionEntity* f,unsigned i) {
        using K=TokenKind;
        const auto& body=f->body->body->items;
        const auto* a=f->scope->bindings->entity;
        const auto* b=f->scope->bindings->next->entity;
        const auto* e=body.size==1?inert_return(body[0]):nullptr;
        if(!e||e->facts||f->scope->children->bindings)return false;
        if(i>=3) {
            const auto* par=str_op_not(e);
            const auto* eq=par&&!par->facts?str_op_binary(par->inner,K::OP_EQ):nullptr;
            return eq&&!eq->facts&&writer_id(eq->left,a,false)&&writer_id(eq->right,b,false);
        }
        const auto* eq=str_op_binary(e,K::OP_EQ);
        if(!eq||eq->right->facts||eq->right->kind!=ExprKind::Literal||!expected_literal(eq->right,"0"))return false;
        const auto* call=writer_call(eq->left,1,nullptr);
        const auto* method=text_owner_.methods[i?111:108];
        if(!method||method->owner!=text_owner_.narrow->scope||!call||call->callee->kind!=ExprKind::Member)return false;
        const auto& m=static_cast<const MemberExpr&>(*call->callee);
        return m.op==K::OP_DOT&&expected_param_name(m.member,method->name)&&
            writer_id(m.base,i==2?b:a,false)&&writer_id(call->arguments[0],i==2?a:b,false);
    }
    bool string_operator_template(const TemplateDecl& t,const Scope* owner) {
        using K=TokenKind;using A=StrOpArg;
        auto& s=string_operators_;
        const unsigned i=s.templates;
        if(!text_owner_.alias||!text_owner_.narrow||owner!=text_owner_.narrow->owner||
           s.next!=1||i>=6||s.finished||t.kind!=DeclKind::ConstrainedTemplate||!t.declaration||
           t.declaration->kind!=DeclKind::Function||!step(t.location))return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        if(!f||!f->is_operator||!str_op_signature(d,f,owner,i<3?K::OP_EQ:K::OP_NE,false,true)||
           !access_words(d.specifiers,{K::KW_INLINE,K::KW_BOOL})||!search_type(f->type->element,SearchType::Bool)||
           !str_op_constraint(t,f)||!str_op_argument(f,0,i%3==2?A::Pointer:A::ConstRef)||
           !str_op_argument(f,1,i%3==1?A::Pointer:A::ConstRef)||!str_op_dependent_body(f,i))return false;
        s.patterns[s.templates++]=f;
        return true;
    }
    bool str_op_binding(const Expr* e,const Entity* param,bool converted=true) {
        if(!param||!param->type||!writer_id(e,param,true)||!render_value(e)||e->facts->flags)return false;
        const auto* t=param->type;
        if(t->kind==TypeKind::LValueReference)t=t->element;
        if(!same_type(e->facts->type,t))return false;
        const auto* cv=e->facts->conversion;
        if(!converted)return !cv;
        if(!cv||!cv->initialization||!same_type(cv->result,t))return false;
        if(t->kind!=TypeKind::Class)
            return writer_scalar(e,LvalueTransform::LvalueToRvalue)&&same_type(cv->target,t);
        return cv->form==ConversionForm::Reference&&cv->first==LvalueTransform::None&&
            cv->second==ValueConversion::None&&!cv->qualification&&cv->target&&
            cv->target->kind==TypeKind::LValueReference&&same_type(cv->target->element,t);
    }
    bool str_op_method(const FunctionEntity* f,const Expr* expr,const Entity* lhs,const Entity* rhs,
                       unsigned method,bool init=false) {
        const auto* g=text_owner_.methods[method];
        const auto* call=writer_call(expr,1,g);
        if(!g||!call||g->owner!=text_owner_.narrow->scope||!g->has_implicit_object()||g->is_operator||
           !checked_type(g->type)||g->type->param_count!=1||!g->type->params||!g->type->element||
           call->callee->kind!=ExprKind::Member||call->callee->adl_only||call->callee->explicit_c_extension||
           call->callee->facts->flags!=kBoundMember||call->callee->facts->entity!=g||
           !same_type(expr->facts->type,g->type->element)||!same_type(call->callee->facts->type,g->type)||
           !str_op_binding(call->arguments[0],rhs)||
           !same_type(call->arguments[0]->facts->conversion->target,g->type->params[0]))return false;
        const auto& m=static_cast<const MemberExpr&>(*call->callee);
        const auto* cv=m.facts->conversion;
        if(m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,g->name)||!str_op_binding(m.base,lhs,false)||
           !cv||cv->form!=ConversionForm::Reference||!cv->implicit_object||cv->initialization||
           cv->first!=LvalueTransform::None||cv->second!=ValueConversion::None||cv->qualification||
           cv->constructor||cv->ambiguous||cv->argument||cv->after||cv->temporary||
           !same_type(cv->result,m.base->facts->type)||!cv->target||
           cv->target->kind!=TypeKind::LValueReference||!same_type(cv->target->element,cv->result))return false;
        if(method==77) {
            if(expr->facts->conversion||!IsVoid(g->type->element))return false;
        }else if(!search_type(g->type->element,SearchType::Int)||!writer_scalar(expr)||
                 expr->facts->conversion->initialization!=init)return false;
        return string_operator_edge(f,g,expr);
    }
    bool str_op_test(const Expr* e,TokenKind op,bool returned) {
        const auto* b=str_op_binary(e,op);
        return b&&access_op(e,FundamentalType::Bool)&&e->facts->category==ValueCategory::PRValue&&
            writer_scalar(e)&&e->facts->conversion->initialization==returned&&
            access_const(b->right,"0",FundamentalType::Int)&&writer_scalar(b->right);
    }
    bool str_op_return(const FunctionEntity* f,const Expr* e,bool moved) {
        const auto* x=e?e->facts:nullptr;
        const auto* c=x?x->conversion:nullptr;
        const auto* a=c?c->argument:nullptr;
        const auto* dst=c?c->constructor:nullptr;
        const auto* cls=moved?text_owner_.narrow:tiny_.category;
        if(!cls||!dst||!dst->constructor||dst->owner!=cls->scope||!explicit_abi_supported(dst)||
           !checked_type(dst->type)||dst->type->param_count!=1||!dst->type->params||x->flags||
           !same_type(c->target,cls->type)||!same_type(c->result,cls->type)||
           c->form!=ConversionForm::Standard||!c->initialization||c->after||c->ambiguous||c->temporary||
           c->first!=LvalueTransform::None||c->second!=ValueConversion::None||!a||!a->initialization||
           a->form!=ConversionForm::Reference||a->temporary||a->constructor||a->after||a->argument||a->ambiguous||
           a->rvalue_reference!=moved||a->first!=LvalueTransform::None||a->second!=ValueConversion::None||
           !same_type(a->target,dst->type->params[0])||!same_type(a->result,x->type)||
           a->target->kind!=(moved?TypeKind::RValueReference:TypeKind::LValueReference)||
           !same_type(a->target->element,x->type))return false;
        if(moved) {
            if(dst!=text_owner_.methods[33]||!dst->nothrow||!same_type(x->type,cls->type)||
               x->category!=ValueCategory::XValue)return false;
        }else if(!dst->implicit||!dst->trivial||!tiny_.bodies.contains(dst)||
                 x->category!=ValueCategory::LValue||x->type->cv!=kConst||
                 !same_type(x->type->unqualified,cls->type))return false;
        return string_operator_edge(f,dst,nullptr);
    }
    bool str_op_ordering_value(const Expr* e,unsigned slot) {
        const auto* v=tiny_.values[slot];
        if(!v||!e||e->kind!=ExprKind::Id||e->adl_only||e->explicit_c_extension||!e->facts||
           e->facts->flags||e->facts->conversion||e->facts->entity!=v||e->facts->category!=ValueCategory::LValue||
           !same_type(e->facts->type,v->type)||v->owner!=tiny_.category->scope)return false;
        const auto* name=static_cast<const IdExpr*>(e)->name;
        return plain_name(name)&&!name->global&&!name->typename_keyword&&name->components.size==2&&
            name->components[0].identifier==tiny_.category->name&&name->last().identifier==v->name;
    }
    bool str_op_three_way(const FunctionEntity* f,const Entity* a,const Entity* b) {
        using K=TokenKind;
        const auto& body=f->body->body->items;
        FPLocal order{};
        if(!tiny_.category||!tiny_.values[0]||body.size!=2||!string_fp_local(order,body[0],f,0)||
           !access_words(order.decl->specifiers,{K::KW_CONST,K::KW_INT})||order.var->type->cv!=kConst||
           !search_type(order.var->type->unqualified,SearchType::Int)||
           !str_op_method(f,order.value,a,b,108,true))return false;
        const auto* e=inert_return(body[1]);
        for(unsigned i=0;i<2;++i) {
            if(!e||e->kind!=ExprKind::Conditional||!e->facts||e->facts->entity||e->facts->flags||
               e->facts->category!=ValueCategory::LValue||!same_type(e->facts->type,tiny_.values[0]->type)||
               (i?bool(e->facts->conversion):!str_op_return(f,e,false)))return false;
            const auto& q=static_cast<const ConditionalExpr&>(*e);
            if(!str_op_test(q.condition,i?K::OP_GT:K::OP_LT,false)||
               !access_id(static_cast<const BinaryExpr*>(q.condition)->left,order.var)||
               !str_op_ordering_value(q.then_expr,i?3:0))return false;
            e=q.else_expr;
        }
        return str_op_ordering_value(e,1);
    }
    bool str_op_relation(const FunctionEntity* f,const Expr* e,const Entity* a,const Entity* b,bool negated) {
        const auto* g=string_operators_.roots[StringOperators::Less];
        if(!g||!writer_scalar(e)||!e->facts->conversion->initialization||
           !search_type(e->facts->type,SearchType::Bool)||e->facts->category!=ValueCategory::PRValue)return false;
        if(negated) {
            const auto* par=str_op_not(e);
            if(!par||!access_op(e,FundamentalType::Bool)||!writer_scalar(par)||
               par->facts->flags!=(kDirectCall|kOperatorCall)||par->facts->entity!=g||
               !search_type(par->facts->type,SearchType::Bool))return false;
            e=par->inner;
        }
        const auto* cmp=str_op_binary(e,TokenKind::OP_LT);
        return cmp&&writer_scalar(e)&&e->facts->conversion->initialization!=negated&&
            search_type(e->facts->type,SearchType::Bool)&&e->facts->category==ValueCategory::PRValue&&
            str_op_binding(cmp->left,a)&&str_op_binding(cmp->right,b)&&string_operator_edge(f,g,e);
    }
    bool str_op_add(const FunctionEntity* f,const Entity* a,const Entity* b,unsigned i) {
        using K=TokenKind;using R=StringOperators;
        const bool local=i==R::AddLeft||i==R::AddCharLeft;
        const auto& body=f->body->body->items;
        const auto* c=text_owner_.narrow;
        if(body.size!=2u+local)return false;
        if(local) {
            FPLocal v{};
            const bool single=i==R::AddCharLeft;
            const auto* g=text_owner_.methods[single?31:28];
            if(!g||!g->constructor||g->owner!=c->scope||!checked_type(g->type)||!g->type->params||
               g->type->param_count!=2u+single||!g->default_arguments||!g->default_arguments[1u+single]||
               !g->parameters||g->parameters->parameters.size!=2u+single||!g->parameters->parameters[1u+single]||
               !g->parameters->parameters[1u+single]->default_argument||
               g->parameters->parameters[1u+single]->default_argument->expression!=g->default_arguments[1u+single]||
               !string_fp_local(v,body[0],f,1u+single)||
               v.decl->specifiers.size!=1||v.decl->specifiers[0].kind!=DeclSpecKind::Name||
               !expected_param_name(v.decl->specifiers[0].name,text_owner_.alias->name)||
               !same_type(v.var->type,c->type)||v.var->constructor!=g)return false;
            const auto* arg=v.init->initializer->arguments[single];
            if(!str_op_binding(arg,a)||!same_type(arg->facts->conversion->target,g->type->params[single]))return false;
            if(single) {
                if(!access_const(v.value,"1",FundamentalType::Int))return false;
                const auto* cv=v.value->facts->conversion;
                if(!cv||cv->form!=ConversionForm::Standard||!cv->initialization||cv->first!=LvalueTransform::None||
                   cv->second!=ValueConversion::IntegralConversion||!same_type(cv->target,g->type->params[0])||
                   !search_type(cv->result,SearchType::Count))return false;
            }
            if(!string_operator_edge(f,g,nullptr))return false;
            a=v.var;
        }
        const auto* add=str_op_binary(slot_expression(body[local]),K::OP_PLUSASS,ExprKind::Assign);
        const auto* g=text_owner_.methods[i==R::AddRight?93:i==R::AddCharRight?95:92];
        if(!g||!g->is_operator||g->operator_token!=K::OP_PLUSASS||g->owner!=c->scope||
           !checked_type(g->type)||g->type->param_count!=1||!g->type->params||!add||!add->facts||
           add->facts->conversion||!same_type(add->facts->type,c->type)||add->facts->category!=ValueCategory::LValue||
           !str_op_binding(add->left,a)||!str_op_binding(add->right,b)||
           !same_type(add->right->facts->conversion->target,g->type->params[0])||!string_operator_edge(f,g,add))return false;
        const auto* e=inert_return(body[1u+local]);
        return e&&e->kind==ExprKind::Id&&!e->explicit_c_extension&&!e->adl_only&&e->facts&&e->facts->entity==a&&
            unqualified_id(e,a->name)&&str_op_return(f,e,true);
    }
    bool string_operator_root(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        using K=TokenKind;using A=StrOpArg;using R=StringOperators;
        auto& s=string_operators_;
        const auto* c=text_owner_.narrow;
        const auto i=s.next;
        if(!f||!c||!text_owner_.alias||owner!=c->owner||!tag_mode(owner)||s.finished||i>=R::Count||
           (i&&s.templates!=6)||!step(d.location))return false;
        const bool swap=i==R::Swap,order=i==R::ThreeWay;
        constexpr K tokens[]={K::OP_ASS,K::OP_LT,K::OP_SPACESHIP,K::OP_LT,K::OP_LT,K::OP_GT,K::OP_LE,K::OP_GE,
            K::OP_PLUS,K::OP_PLUS,K::OP_PLUS,K::OP_PLUS,K::OP_PLUS};
        if(f->is_operator==swap||!str_op_signature(d,f,owner,tokens[i],swap||order,false))return false;
        const auto* result=f->type->element;
        const auto& spec=d.specifiers;
        if(swap) {
            if(!access_words(spec,{K::KW_INLINE,K::KW_VOID})||!IsVoid(result)||result->cv||
               !text_owner_.methods[77]||f->name!=text_owner_.methods[77]->name)return false;
        }else if(order||i>=R::Add) {
            if(spec.size!=2||!search_word(spec[0],K::KW_INLINE)||spec[1].kind!=DeclSpecKind::Name||
               (order&&!tiny_.category)||!same_type(result,order?tiny_.category->type:c->type)||
               !expected_param_name(spec[1].name,order?tiny_.category->name:text_owner_.alias->name))return false;
        }else if(!access_words(spec,{K::KW_INLINE,K::KW_BOOL})||!search_type(result,SearchType::Bool))return false;
        A lhs=A::ConstRef,rhs=A::ConstRef;
        if(swap)lhs=rhs=A::Ref;
        else if(i==R::LessLeft||i==R::AddLeft)lhs=A::Pointer;
        else if(i==R::AddCharLeft)lhs=A::Char;
        else if(i>=R::Add)lhs=A::Value;
        if(i==R::LessRight||i==R::AddRight)rhs=A::Pointer;
        else if(i==R::AddCharRight)rhs=A::Char;
        if(!str_op_argument(f,0,lhs)||!str_op_argument(f,1,rhs))return false;
        const auto* a=f->scope->bindings->entity;
        const auto* b=f->scope->bindings->next->entity;
        const auto& body=f->body->body->items;
        const bool local=order||i==R::AddLeft||i==R::AddCharLeft;
        const auto* decl=f->scope->children->bindings;
        if(local?(!decl||decl->next):bool(decl))return false;
        if(order) {
            if(!str_op_three_way(f,a,b))return false;
        }else if(i>=R::Add) {
            if(!str_op_add(f,a,b,i))return false;
        }else {
            if(body.size!=1)return false;
            const auto* e=inert_return(body[0]);
            if(swap) {
                if(!str_op_method(f,slot_expression(body[0]),a,b,77))return false;
            }else if(i<=R::LessLeft) {
                const bool reverse=i==R::LessLeft;
                if(!str_op_test(e,reverse?K::OP_GT:K::OP_LT,true)||
                   !str_op_method(f,static_cast<const BinaryExpr*>(e)->left,reverse?b:a,reverse?a:b,
                                  i==R::Less?108:111))return false;
            }else if(!str_op_relation(f,e,i==R::GreaterEqual?a:b,i==R::GreaterEqual?b:a,
                                       i!=R::Greater))return false;
        }
        s.roots[s.next++]=f;
        return true;
    }
    bool str_op_related(const Entity* e) const {
        if(!e||e->kind!=EntityKind::Function)return false;
        const auto* f=static_cast<const FunctionEntity*>(e);
        return string_operator_member(f)||string_operator_member(f->primary)||string_operator_member(PatternOf(f));
    }
    bool string_operator_instance(const SpecializationKey& key,const Entity* e) {
        auto& s=string_operators_;
        if(str_op_related(key.primary)||str_op_related(e))return false;
        if(!s.dependent)return true;
        if(e!=s.dependent) {
            if(key.primary!=text_owner_.primary||!e||e->kind!=EntityKind::Class)return true;
            const auto* f=static_cast<const ClassEntity*>(e)->templ;
            return f&&!f->dependent;
        }
        const auto* cls=s.dependent;
        const auto* k=cls->templ;
        const auto* p=text_owner_.primary;
        // Each typed occurrence (2+1+1, twice) and each of the six
        // constraint type-ids shares this key. One miss and 13 hits.
        if(s.observed_key||s.finished||!p||!k||key.primary!=p||key.arguments!=k->arguments||
           key.count!=3||!key.arguments||!k->dependent||!k->primary_arguments||k->pattern!=p||
           k->argument_count!=3||k->dependent_repeats!=13||k->role!=TemplateRole::Specialization||
           k->partial||k->head||k->explicit_specialization||k->explicit_instantiation||k->extern_instantiation||
           k->definition||k->definition_parameters||k->alias_stand_in||k->definition_state!=FactState::NotStarted||
           cls->owner!=p->owner||cls->name!=p->name||cls->key!=p->key||cls->layout!=FactState::NotStarted||
           cls->complete||cls->scope||!checked_type(cls->type)||cls->type->cv||ClassOf(cls->type)!=cls||
           NativeStrictTemplateAudit::existing_family(analyzer_,p,key.arguments,3)!=cls)return false;
        s.observed_key=true;
        return true;
    }
    bool string_operator_finish() {
        auto& s=string_operators_;
        if(!s.next)return !s.templates&&!s.dependent&&s.edges.empty()&&!text_owner_.alias;
        const auto* uses=analyzer_.native_function_uses();
        const auto* requests=analyzer_.native_constraint_uses();
        if(s.finished||!s.observed_key||s.next!=StringOperators::Count||s.templates!=6||
           s.constraints.size()!=6||s.edges.size()!=21||!uses||!requests||
           !NativeStrictTemplateAudit::dormant_constraints(analyzer_,budget_,s.constraints))return false;
        for(auto* f:s.patterns)
            if(!alloc_quiet(f)||definitions_.contains(f)||template_patterns_.contains(f))return false;
        for(auto* f:s.roots) {
            const unsigned n=f==s.roots[StringOperators::Less]?3:0;
            if(!f||f->used||f->odr_use_observations!=n||string_operator_calls(f)!=n||
               bool(f->demand_node)!=bool(n)||(n&&(!f->demand_node->call||f->demand_node->function!=f))||
               definitions_.contains(f)||template_patterns_.contains(f))return false;
        }
        for(auto* f:analyzer_.explicit_instantiations())if(!step(UINT32_MAX)||str_op_related(f))return false;
        for(const auto& r:*requests)
            if(!step(UINT32_MAX)||s.constraints.contains(r.predicate)||str_op_related(r.caller))return false;
        auto pending=s.edges;
        for(const auto& e:*uses) {
            if(!step(UINT32_MAX))return false;
            if(!str_op_related(e.caller)&&!str_op_related(e.target))continue;
            unsigned i=0;
            while(i<pending.size()&&!render_same(pending[i],e))++i;
            if(i==pending.size())return false;
            pending[i]=pending.back();pending.pop_back();
        }
        if(!pending.empty())return false;
        out_.lookup_identity_checks+=s.edges.size()+14;
        s.finished=true;
        return true;
    }

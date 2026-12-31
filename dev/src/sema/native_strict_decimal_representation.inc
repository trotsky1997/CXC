// SPDX-License-Identifier: Apache-2.0
// Dormant conversion records. Only the two verified capacity aliases may
// form the class. Both the original pattern and each demanded clone must
// follow the same grammar. This does not authorize execution.
    enum class Render {
        Value,Style,Precision,Upper,Alt,Binary,Significand,Scale,Digits,Near,Nan,
        RawExponent,Unit,Fraction,Normalize,Remove,Half,Tail,Count,Alphabet,Label,Index,
        Scientific,Keep,Point,ShortLength,FixedLength,End,
        Mantissa,Exponent,Places,Mark,Special,Alternate,Negative,Text,Size,Split,
        Capacity,False,Select,At,Not,Minus,Inc,Dec,Int,Wide,Width,Large,Default,
        FixedStyle,ScientificStyle,GeneralStyle,HexStyle,RawSign,RawBits,MaxDigits,
        // Calls with prescribed targets, receiver and arity.
        FractionFn,ImplicitFn,InfinityFn,NegativeFn,MagnitudeFn,ExponentFn,FiniteFn,
        MantissaFn,ScaleFn,Trim,Cut,Round,Hex,BitWidth,Expand,Shortest,Length,DefaultLength
    };
    struct RenderFrame {
        const FormatEntry* entry=nullptr;
        const Type* actual=nullptr;
        const FunctionEntity* function=nullptr;
        const FunctionEntity* hex=nullptr;
        const TemplateParameterEntity* type=nullptr;
        const Identifier* style=nullptr;
        const Identifier* sign=nullptr;
        const Identifier* bits=nullptr;
        const ClassEntity* binary=nullptr;
        const Entity* locals[unsigned(Render::End)]{};
        const Entity* get(Render part) const {return locals[unsigned(part)];}
    };
    struct RenderTerm {
        enum Kind { Role,Op,Literal } kind;
        Render part{};
        TokenKind op{};
        const char* text=nullptr;
        RenderTerm(Render p):kind(Role),part(p) {}
        RenderTerm(TokenKind k):kind(Op),op(k) {}
        RenderTerm(const char* s):kind(Literal),text(s) {}
    };
    using RenderRule=std::initializer_list<RenderTerm>;
#include "sema/native_strict_decimal_active.inc"

    bool render_bind(RenderFrame& f,Render role,const Entity* entity) {
        using P=Render;
        if(!entity||!entity->name||f.get(role))return false;
        const auto* id=entity->name;
        for(unsigned i=0;i<unsigned(P::End);++i)
            if(f.locals[i]&&f.locals[i]->name==id&&
               !(role==P::Remove&&i==unsigned(P::Normalize)))return false;
        for(unsigned i=3;i<10;++i)
            if(emit_.declarations.fields[i]->name==id&&
               !(role==P::RawExponent&&i==unsigned(EmitSlot::Exponent)))return false;
        if(id==formatting_.primary->templ->head->parameters[0]->name||id==f.style||
           (f.type&&id==f.type->name)||id==expansion_.wide_name||id==expansion_.primary->name||
           id==fp_exp_length()->name||id==fp_binary()->name||id==fp_shortest()->name||
           (f.hex&&id==f.hex->name)||graph_.names.find(formatting_.primary->owner,id))return false;
        f.locals[unsigned(role)]=entity;
        return true;
    }
    bool render_binary(const RenderFrame& frame,const NameComponent& part) {
        return frame.binary&&frame.type&&sequence_id(part,fp_binary(),1)&&
            selector_written_type_arg(part.arguments[0],frame.type->name)&&
            element_lookup(frame.function->scope,fp_binary()->owner,part.identifier,part.location)&&
            (frame.entry?render_binary_use(frame.binary,frame.actual):fp_binary_form(frame.binary));
    }
    bool render_binary_type(RenderFrame& frame,const DeclSpecifier& spec,const Type* type) {
        const auto* n=spec.kind==DeclSpecKind::Name?spec.name:nullptr;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !checked_type(type)||type->kind!=TypeKind::Class||type->cv)return false;
        const auto* c=ClassOf(type);
        const auto* t=c?c->templ:nullptr;
        if(!t||t->pattern!=fp_binary()||t->argument_count!=1||!t->arguments||frame.binary)return false;
        if(!frame.entry&&(!t->dependent||!same_type(t->arguments[0],frame.type->type)||c->complete||c->scope))
            return false;
        frame.binary=c;
        return render_binary(frame,n->last());
    }
    bool render_member(const RenderFrame& frame,const Expr* e,const Identifier* id,bool mantissa) {
        if(!e||e->kind!=ExprKind::Member||e->facts||e->explicit_c_extension||e->adl_only)return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        const auto* object=mantissa?emit_.declarations.get(EmitSlot::Mantissa):frame.get(Render::Binary);
        return m.op==TokenKind::OP_DOT&&writer_id(m.base,object,false)&&expected_param_name(m.member,id);
    }
    bool render_binary_call(const RenderFrame& f,const Expr* e,Render p) {
        using P=Render;
        const unsigned index=p==P::FractionFn?2:p==P::ImplicitFn?4:p==P::InfinityFn?6:
            9+unsigned(p)-unsigned(P::NegativeFn);
        const auto* d=fp_binary()->templ->definition->members[index];
        if(!d||d->kind!=DeclKind::Function)return false;
        const auto* fn=function(static_cast<const FunctionDecl&>(*d).declared);
        if(!fn||fn->owner!=fp_binary()->scope||!fn->name)return false;
        if(p!=P::FractionFn&&p!=P::ImplicitFn)return render_member(f,e,fn->name,false);
        const auto* n=expected_id(e);
        return n&&!n->global&&!n->typename_keyword&&n->dependent_qualifier&&n->components.size==2&&
            render_binary(f,n->components[0])&&invoke_component(n->last(),0)&&n->last().identifier==fn->name;
    }
    bool render_call(RenderFrame& f,const Expr* e,Render p,const RenderTerm*& next,const RenderTerm* end) {
        using P=Render;
        const unsigned count=p<=P::Trim?0:p==P::Cut||p==P::Length?2:p==P::Hex||p==P::Expand?3:
            p==P::Shortest?5:1;
        if(f.entry)return render_selected(f,e,p,count,next,end);
        const auto* resolved=p==P::DefaultLength?fp_exp_length():nullptr;
        const auto* call=writer_call(e,count,resolved);
        if(!call)return false;
        const auto* callee=call->callee;
        if(p<P::Trim) {
            if(!render_binary_call(f,callee,p))return false;
        }else if(p<=P::Round) {
            const auto* fn=decimal_.methods[p==P::Trim?0:p==P::Cut?2:3];
            if(!fn||!render_member(f,callee,fn->name,true))return false;
        }else if(p==P::BitWidth) {
            const auto* n=expected_id(callee);
            if(!n||!bits_.width||!element_namespace(f.function->scope,n,bits_.width->owner,1)||
               !invoke_component(n->last(),0)||n->last().identifier!=bits_.width->name)return false;
        }else {
            const auto* fn=p==P::Hex?f.hex:p==P::Expand?expansion_.primary:
                p==P::Shortest?fp_shortest():fp_exp_length();
            if(!fn||!unqualified_id(callee,fn->name)||
               !element_lookup(f.function->scope,fn->owner,fn->name,e->location)||
               (resolved&&(!writer_id(callee,fn,true)||!fp_length_pattern(call))))return false;
            const auto* slot=graph_.names.find(fn->owner,fn->name);
            if(!slot||!slot->functions||slot->functions->next||function(slot->functions->binding)!=fn)return false;
        }
        for(auto* a:call->arguments)if(!render_term(f,a,next,end))return false;
        return true;
    }
    bool render_ref(RenderFrame& f,const Expr* e,Render p) {
        using P=Render;
        if(f.entry)return render_read(f,e,p);
        if(p<P::End)return writer_id(e,f.get(p),e->facts!=nullptr);
        if(e->facts)return false;
        if(p>=P::Mantissa&&p<=P::Negative)
            return writer_id(e,emit_.declarations.fields[3+unsigned(p)-unsigned(P::Mantissa)],false);
        if(p>=P::Text&&p<=P::Split)
            return render_member(f,e,decimal_.fields[unsigned(p)-unsigned(P::Text)]->name,true);
        if(p==P::Capacity)
            return unqualified_id(e,formatting_.primary->templ->head->parameters[0]->name);
        if(p==P::False)return emit_keyword(e,TokenKind::KW_FALSE);
        if(p>=P::FixedStyle&&p<=P::HexStyle) {
            const auto* n=expected_id(e);
            const auto& choice=fp_style()->definition->enumerators[1+unsigned(p)-unsigned(P::FixedStyle)];
            return n&&!n->global&&!n->typename_keyword&&n->dependent_qualifier&&n->components.size==2&&
                invoke_component(n->components[0],0)&&n->components[0].identifier==f.style&&
                invoke_component(n->last(),0)&&n->last().identifier==choice.name;
        }
        if(p==P::MaxDigits)return fp_numeric(f.function->scope,f.type,e,FpNumeric::MaxDigits10);
        if(p!=P::RawSign&&p!=P::RawBits)return false;
        // The x87 carrier is still dependent. Its two projections must
        // differ. A concrete carrier and its layout are not admitted.
        if(e->kind!=ExprKind::Member)return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        if(m.op!=TokenKind::OP_DOT||!writer_id(m.base,f.get(P::Value),false)||
           !plain_name(m.member)||m.member->qualified())return false;
        const auto* id=m.member->last().identifier;
        auto& field=p==P::RawSign?f.sign:f.bits;
        if(!id||(field&&field!=id))return false;
        field=id;
        return f.sign!=f.bits;
    }
    bool render_term(RenderFrame& f,const Expr* e,const RenderTerm*& next,const RenderTerm* end) {
        using P=Render;using K=TokenKind;
        e=bare(e);
        if(next==end||!e||e->explicit_c_extension||e->adl_only||!step(e->location))return false;
        const auto& node=*next++;
        const auto p=node.part;
        if(node.kind==RenderTerm::Role&&p>=P::FractionFn)return render_call(f,e,p,next,end);
        if(f.entry?!render_value(e):!expansion_value(e,false))return false;
        if(node.kind==RenderTerm::Literal) {
            if(*node.text!='@')return expected_literal(e,node.text);
            std::string decoded;
            if(f.entry)return render_label(e,node.text+1);
            return writer_literal(e,decoded,false)&&decoded==node.text+1;
        }
        if(node.kind==RenderTerm::Op) {
            const auto k=node.op;
            const bool write=k==K::OP_ASS||k==K::OP_MINUSASS||k==K::OP_LSHIFTASS||k==K::OP_RSHIFTASS;
            const auto* x=expected_binary(e,k,write?ExprKind::Assign:ExprKind::Binary);
            return x&&!x->alternative&&(!e->facts||!e->facts->entity)&&
                render_term(f,x->left,next,end)&&render_term(f,x->right,next,end);
        }
        if(p==P::Select) {
            if(e->kind!=ExprKind::Conditional||(!f.entry&&e->facts))return false;
            const auto& x=static_cast<const ConditionalExpr&>(*e);
            return render_term(f,x.condition,next,end)&&render_term(f,x.then_expr,next,end)&&
                render_term(f,x.else_expr,next,end);
        }
        if(p==P::At) {
            if(e->kind!=ExprKind::Subscript||(!f.entry&&e->facts))return false;
            const auto& x=static_cast<const SubscriptExpr&>(*e);
            return !x.extended_subscript&&x.multi_arguments.empty()&&
                render_term(f,x.base,next,end)&&render_term(f,x.index,next,end);
        }
        if(p>=P::Not&&p<=P::Dec) {
            if(e->kind!=ExprKind::Unary)return false;
            const auto& x=static_cast<const UnaryExpr&>(*e);
            const auto op=p==P::Not?K::OP_LNOT:p==P::Minus?K::OP_MINUS:p==P::Inc?K::OP_INC:K::OP_DEC;
            return !x.alternative&&x.op==op&&render_term(f,x.operand,next,end);
        }
        if(p==P::Large) {
            if(e->kind!=ExprKind::Cast||(!f.entry&&e->facts))return false;
            const auto& x=static_cast<const CastExpr&>(*e);
            return x.cast==K::KW_STATIC_CAST&&x.type&&!x.type->declarator&&x.type->specifiers.size==2&&
                search_word(x.type->specifiers[0],K::KW_LONG)&&search_word(x.type->specifiers[1],K::KW_LONG)&&
                render_term(f,x.operand,next,end);
        }
        if(p==P::Int||p==P::Width||p==P::Wide||p==P::Default) {
            if(e->kind!=ExprKind::FunctionalCast)return false;
            const auto& x=static_cast<const FunctionalCastExpr&>(*e);
            if(x.compound_type||x.compound_storage||x.aggregate||x.compound_static||x.compound_static_copy||
               x.type.size!=1)return false;
            if(p==P::Default)return view_named(x.type[0],f.style)&&x.arguments.empty()&&
                x.braced&&render_empty(x.braced);
            if(x.braced||x.arguments.size!=1)return false;
            if(p==P::Int?!search_word(x.type[0],K::KW_INT):p==P::Wide?
               !view_named(x.type[0],expansion_.wide_name):!writer_type(formatting_.primary->owner,x.type[0],true))
                return false;
            return render_term(f,x.arguments[0],next,end);
        }
        return render_ref(f,e,p);
    }
    bool render_expr(RenderFrame& f,const Expr* e,RenderRule tokens) {
        const auto* next=tokens.begin();
        return render_term(f,e,next,tokens.end())&&next==tokens.end();
    }
    static bool render_empty(const Expr* e) {
        if(!e||e->kind!=ExprKind::BracedInit||e->facts)return false;
        const auto& x=static_cast<const BracedInitList&>(*e);
        return x.elements.empty()&&!x.trailing_comma&&!x.has_c_designators&&!x.designators&&
            x.c_designators.empty()&&!x.union_member&&!x.result_source;
    }
    bool render_method(RenderFrame& a,const Binding* b,const Declarator* declarator,const FunctionBody& body,
                       uint32_t location,unsigned count) {
        using K=TokenKind;
        const auto* c=formatting_.primary;
        const auto* f=function(b);
        const bool ctor=count==5,templated=count!=0;
        if(!f||!b||!declarator||!f->name||b->name!=f->name||!binding_identity(b)||
           b->kind!=BindingKind::Function||b->access!=Access::Public||b->declared_in!=c->scope||
           b->hidden||b->invisible||b->introduced_by_using||!same_type(b->type,f->type)||
           !f->defined||f->is_static||!f->is_constexpr||f->is_consteval||!f->member||
           !f->inline_member||!f->is_inline||f->used||f->implicit||f->constructor!=ctor||
           f->destructor||f->is_virtual||f->nothrow||f->noexcept_pending||f->explicit_object||
           f->is_operator||f->deleted||f->defaulted||f->c_linkage||f->contracts||
           f->constraint_predicate||f->noreturn||f->naked||f->always_inline||f->gnu_inline||
           f->unavailable||f->overloadable||graph_.asm_label(f)||graph_.symbol_attributes(f)||
           f->templated!=templated||bool(f->templ)!=templated||f->instantiated||f->primary||
           f->explicit_instantiation||f->explicit_specialization||f->extern_instantiation||
           f->instantiation!=FactState::NotStarted||f->definition_demanded||f->odr_use_observations||
           f->demand_node||f->demands||f->last_demand||PatternOf(f)||ArgumentsOf(f)||
           f->definition_location!=location+1||f->body!=&body||!body.body||body.try_block||
           body.reserved_call||bool(body.ctor_initializer)!=ctor||f->unanalyzed_body||
           f->owner!=c->scope||!f->scope||f->scope->directives||f->scope->entity!=f||
           f->scope->kind!=ScopeKind::Function||bool(f->template_parameters)!=templated||
           f->scope->parent!=(templated?f->template_parameters:c->scope))return false;
        if(templated&&(f->templ->trailing_result||f->templ->definition_type||
           f->template_parameters->parent!=c->scope||!HeadOf(f)))return false;
        if(ctor) {
            if(declarator->attributes||declarator->nested||declarator->abstract||declarator->c_prototype_star||
               declarator->c_nested_type_attributes||!declarator->pointers.empty()||declarator->suffixes.size!=1||
               declarator->pack!=PackPosition::None||!expected_param_name(declarator->name,c->name))return false;
        }else if(!probe_name(declarator,b,c->scope,true))return false;
        const auto* item=graph_.names.find(c->scope,f->name);
        const auto& clause=declarator->suffixes[0];
        const auto* t=f->type;
        const auto* params=f->parameters;
        if(!item||item->value!=b||!item->functions||item->functions->binding!=b||item->functions->next||
           !checked_type(t)||t->kind!=TypeKind::Function||!checked_type(t->element)||t->element->cv||
           t->cv||t->function_cv!=(templated?0:kConst)||t->variadic||t->param_count!=count||
           (count&&!t->params)||!params||params->has_defaults!=ctor||bool(f->default_arguments)!=ctor||
           params->parameters.size!=count||params->ellipsis||params->c_prototype_star||
           clause.kind!=DeclaratorSuffixKind::Function||clause.parameters!=params||
           clause.qualifiers.size!=unsigned(!templated))return false;
        if(templated?!IsVoid(t->element):!same_type(t->element,decimal_.size)||
           clause.qualifiers[0].kind!=FunctionQualifierKind::Cv||clause.qualifiers[0].token!=K::KW_CONST)return false;
        a.function=f;
        return true;
    }
    bool render_parameters(RenderFrame& a,const TemplateDecl& d,bool ctor) {
        using P=Render;using K=TokenKind;
        const auto* fn=a.function;
        const auto* h=HeadOf(fn);
        const auto* scope=fn->template_parameters;
        if(!d.parameters||TemplateConstraint(d)||h->count!=(ctor?2u:1u)||!h->parameters||
           h->trailing_pack!=h->count||d.parameters->parameters.size!=h->count||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h))return false;
        for(unsigned i=0;i<h->count;++i) {
            if(!selector_type_head(d.parameters->parameters[i],h->parameters[i],scope,i,false,
                                   h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr,
                                   i?fp_style()->name:nullptr)||h->parameters[i]->owner!=scope||
               h->parameters[i]->name==formatting_.primary->templ->head->parameters[0]->name||
               graph_.names.find(formatting_.primary->scope,h->parameters[i]->name)||
               graph_.names.find(formatting_.primary->owner,h->parameters[i]->name))return false;
        }
        a.type=h->parameters[0];
        const auto* b=fn->scope->bindings;
        for(unsigned i=0;i<fn->type->param_count;++i) {
            const auto* p=fn->parameters->parameters[i];
            const auto* t=fn->type->params[i];
            if(!p||!b||!b->name||p->explicit_object||!probe_name(p->declarator,b,fn->scope,false)||
               p->specifiers.size!=1||!exchange_parameter(fn->scope,b,b->name,t)||!checked_type(t)||t->cv||
               (ctor&&b->name==h->parameters[1]->name))return false;
            const auto& type=p->specifiers[0];
            const auto role=ctor?static_cast<P>(i):i==0?P::Binary:i==1?P::Precision:P::Upper;
            if(role==P::Binary) {
                if(!render_binary_type(a,type,t))return false;
            }else if(role==P::Value||role==P::Style) {
                const auto* tp=h->parameters[i];
                if(!view_named(type,tp->name)||!same_type(t,tp->type))return false;
            }else if(role==P::Precision?!search_word(type,K::KW_INT)||!search_type(t,SearchType::Int):
                     !search_word(type,K::KW_BOOL)||!search_type(t,SearchType::Bool))return false;
            const auto* init=p->default_argument;
            if(ctor&&i) {
                if(!init||init->kind!=InitializerKind::Assign||init->array_copy||!init->arguments.empty()||
                   !init->expression||fn->default_arguments[i]!=init->expression)return false;
                if(i==1?!render_empty(init->expression):i==2?!render_expr(a,init->expression,{P::Minus,"1"}):
                   !render_expr(a,init->expression,{P::False}))return false;
            }else if(init||(ctor&&fn->default_arguments[0]))return false;
            if(!render_bind(a,role,b->entity))return false;
            b=b->next;
        }
        return !b;
    }
    bool render_local(RenderFrame& a,const SimpleDecl* decl,Render part,RenderRule init) {
        using P=Render;using K=TokenKind;
        const bool pair=part==P::Scale||part==P::Digits||part==P::Near||part==P::Nan;
        const bool second=part==P::Digits||part==P::Nan;
        const bool pointer=part==P::Alphabet||part==P::Label;
        const bool ctxt=part==P::Fraction||part==P::Unit;
        const bool inferred=part==P::ShortLength||part==P::FixedLength;
        const bool readonly=ctxt||inferred||pointer||part==P::Normalize||part==P::Remove||
            part==P::Half||part==P::Tail||part==P::RawExponent;
        const bool computed=part==P::Significand&&!a.function->constructor;
        const bool wide=part==P::Unit||part==P::Half||part==P::Tail||(part==P::Significand&&!computed);
        if(!decl||decl->decomposition||decl->attributes||decl->declarators.size!=1u+pair||
           decl->specifiers.size!=1u+readonly||(readonly&&!search_word(decl->specifiers[0],ctxt?K::KW_CONSTEXPR:K::KW_CONST)))
            return false;
        const auto& type=decl->specifiers[unsigned(readonly)];
        const auto& x=decl->declarators[unsigned(second)];
        const auto* b=x.declared;
        const auto* scope=b?b->declared_in:nullptr;
        const auto* slot=scope&&b->name?graph_.names.find(scope,b->name):nullptr;
        if(!scope||!slot||slot->value!=b||slot->type||scope->kind!=ScopeKind::Block||scope->directives||
           !enclosing_scope(a.function->scope,scope)||b->kind!=BindingKind::Variable||b->hidden||b->invisible||
           b->introduced_by_using||!b->entity||b->entity->kind!=EntityKind::Variable||b->entity->owner!=scope||
           b->entity->name!=b->name||!automatic(b->entity)||!same_type(b->type,b->entity->type)||
           !checked_type(b->type)||b->type->cv!=(readonly&&!pointer?kConst:0))return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(v->alignment_request||v->is_constexpr!=ctxt||v->asm_gpr||v->member||v->structured_binding||
           bool(v->constructor)!=bool(a.entry&&part==P::Binary)||
           v->is_static||v->is_thread_local||v->is_extern||v->c_scope_cleanup||graph_.asm_label(v)||
           graph_.symbol_attributes(v)||!render_bind(a,part,v))return false;
        if(pointer) {
            if(!cast_reference_declarator(x.declarator,K::OP_STAR,false,false)||
               !expected_param_name(x.declarator->name,b->name)||!search_word(type,K::KW_CHAR)||
               !search_type(b->type,SearchType::Read))return false;
        }else if(!probe_name(x.declarator,b,scope,false))return false;
        else if(part==P::Binary) {
            if(!render_binary_type(a,type,b->type)||(a.entry&&!render_binary_init(a,v->constructor)))return false;
        }else if(wide) {
            if(!view_named(type,expansion_.wide_name)||!same_type(b->type->unqualified,expansion_.wide))return false;
        }else if(inferred||computed) {
            if(!search_word(type,K::KW_AUTO))return false;
            if(a.entry) {
                if(b->type->dependence==2||(computed?!same_type(b->type,expansion_.wide):!int32(b->type)))return false;
            }else if(part==P::ShortLength?!int32(b->type):!b->dependent)return false;
        }else if(part==P::Near||part==P::Nan||part==P::Scientific) {
            if(!search_word(type,K::KW_BOOL)||!search_type(b->type,SearchType::Bool))return false;
        }else if(!search_word(type,K::KW_INT)||!int32(b->type))return false;
        const auto* value=x.initializer;
        if(init.size()==0)return !value;
        if(!value||value->array_copy)return false;
        if(part==P::Binary)return value->kind==InitializerKind::Parenthesized&&!value->expression&&
            value->arguments.size==1&&render_expr(a,value->arguments[0],init);
        return value->kind==InitializerKind::Assign&&value->arguments.empty()&&render_expr(a,value->expression,init);
    }
    bool render_var(RenderFrame& a,const Stmt* s,Render part,RenderRule init) {
        const auto* d=iterator_declaration(s,DeclKind::Simple);
        return d&&!s->selection_init&&render_local(a,static_cast<const SimpleDecl*>(d),part,init);
    }
    bool render_statement(RenderFrame& a,const Stmt* s,RenderRule rule) {
        return s&&!s->selection_init&&!s->c_float_settings&&render_expr(a,search_expr(s),rule);
    }
    static bool render_exit(const Stmt* s) {
        return s&&s->kind==StmtKind::Return&&!s->selection_init&&!inert_return(s);
    }
    const IfStmt* render_if(RenderFrame& a,const Stmt* stmt,RenderRule rule,bool paired=false) {
        const auto* u=emit_branch(stmt,paired);
        return u&&render_expr(a,u->condition.expression,rule)?u:nullptr;
    }
    const Stmt* render_loop(RenderFrame& a,const Stmt* s,bool lower) {
        using P=Render;using K=TokenKind;
        if(!s||s->kind!=StmtKind::For||s->selection_init)return nullptr;
        const auto& x=static_cast<const ForStmt&>(*s);
        if(x.init_expression||!x.init_declaration||x.init_declaration->kind!=DeclKind::Simple||
           !x.condition||x.condition->declaration)return nullptr;
        const auto* declaration=static_cast<const SimpleDecl*>(x.init_declaration);
        if(lower) {
            if(!render_local(a,declaration,P::Index,{P::Count})||
               !render_expr(a,x.condition->expression,{K::OP_GE,P::Index,"0"})||
               !render_expr(a,x.iteration,{P::Dec,P::Index}))return nullptr;
        }else if(!render_local(a,declaration,P::Index,{"0"})||
                 !render_expr(a,x.condition->expression,{K::OP_LT,P::Index,"3"})||
                 !render_expr(a,x.iteration,{P::Inc,P::Index}))return nullptr;
        return x.body;
    }
    bool render_length(const Decl* d) {
        using P=Render;using K=TokenKind;
        if(!d||d->kind!=DeclKind::Function)return false;
        const auto& x=static_cast<const FunctionDecl&>(*d);
        RenderFrame a;
        if(x.attributes||x.specifiers.size!=2||!search_word(x.specifiers[0],K::KW_CONSTEXPR)||
           !writer_type(formatting_.primary->owner,x.specifiers[1],true)||
           !render_method(a,x.declared,x.declarator,x.body,x.location,0)||a.function->scope->bindings)return false;
        return render_length_body(a,x.body.body);
    }
    bool render_length_body(RenderFrame& a,const Stmt* s) {
        using P=Render;using K=TokenKind;
        const auto* body=expansion_block(s,1);
        return body&&render_expr(a,inert_return((*body)[0]),{
            K::OP_PLUS,K::OP_PLUS,K::OP_PLUS,
            P::Width,P::Select,K::OP_GT,P::Split,"0",P::Split,"1",P::Places,
            K::OP_LOR,K::OP_NE,P::Places,"0",P::Alternate,
            P::Select,P::Mark,P::Length,P::Exponent,
            K::OP_LOR,K::OP_EQ,P::Mark,"'e'",K::OP_EQ,P::Mark,"'E'","0"});
    }

    bool render_hex(RenderFrame& a,const Decl* d) {
        using P=Render;using K=TokenKind;
        if(!d||d->kind!=DeclKind::Template)return false;
        const auto& t=static_cast<const TemplateDecl&>(*d);
        if(!t.declaration||t.declaration->kind!=DeclKind::Function)return false;
        const auto& x=static_cast<const FunctionDecl&>(*t.declaration);
        if(x.attributes||x.specifiers.size!=2||!search_word(x.specifiers[0],K::KW_CONSTEXPR)||
           !search_word(x.specifiers[1],K::KW_VOID)||!render_method(a,x.declared,x.declarator,x.body,x.location,3)||
           !render_parameters(a,t,false))return false;
        return render_hex_body(a,x.body.body);
    }
    bool render_hex_body(RenderFrame& a,const CompoundStmt* s) {
        using P=Render;using K=TokenKind;
        if(!expansion_block(s,13))return false;
        const auto& b=s->items;
        if(!render_var(a,b[0],P::Significand,{P::MantissaFn})||
           !render_var(a,b[1],P::Fraction,{P::FractionFn})||
           !render_statement(a,b[2],{K::OP_ASS,P::Mark,P::Select,P::Upper,"'P'","'p'"})||
           !render_statement(a,b[3],{K::OP_ASS,P::Exponent,P::Select,P::Significand,
                                     K::OP_PLUS,P::ScaleFn,P::Fraction,"0"}))return false;
        const auto* adjust=render_if(a,b[4],{K::OP_LAND,K::OP_LAND,K::OP_LT,P::Precision,"0",
                                               P::Significand,K::OP_LT,P::Significand,P::ImplicitFn});
        const auto* normal=adjust?expansion_block(adjust->then_branch,3):nullptr;
        if(!normal||!render_var(a,(*normal)[0],P::Normalize,{K::OP_MINUS,K::OP_PLUS,P::Fraction,"1",
                                                             P::Int,P::BitWidth,P::Significand})||
           !render_statement(a,(*normal)[1],{K::OP_MINUSASS,P::Exponent,P::Normalize})||
           !render_statement(a,(*normal)[2],{K::OP_LSHIFTASS,P::Significand,P::Normalize})||
           !render_var(a,b[5],P::Count,{K::OP_DIV,K::OP_PLUS,P::Fraction,"3","4"})||
           !render_statement(a,b[6],{K::OP_LSHIFTASS,P::Significand,K::OP_MINUS,K::OP_STAR,P::Count,"4",P::Fraction}))
            return false;
        const auto* trim=render_if(a,b[7],{K::OP_LAND,K::OP_GE,P::Precision,"0",K::OP_LT,P::Precision,P::Count});
        const auto* round=trim?expansion_block(trim->then_branch,6):nullptr;
        if(!round||!render_var(a,(*round)[0],P::Remove,{K::OP_STAR,K::OP_MINUS,P::Count,P::Precision,"4"})||
           !render_var(a,(*round)[1],P::Half,{K::OP_LSHIFT,P::Wide,"1",K::OP_MINUS,P::Remove,"1"})||
           !render_var(a,(*round)[2],P::Tail,{K::OP_AMP,P::Significand,K::OP_MINUS,K::OP_LSHIFT,P::Half,"1","1"})||
           !render_statement(a,(*round)[3],{K::OP_RSHIFTASS,P::Significand,P::Remove}))return false;
        const auto* up=render_if(a,(*round)[4],{K::OP_LOR,K::OP_GT,P::Tail,P::Half,
                                                  K::OP_LAND,K::OP_EQ,P::Tail,P::Half,K::OP_AMP,P::Significand,"1"});
        if(!up||!render_statement(a,up->then_branch,{P::Inc,P::Significand})||
           !render_statement(a,(*round)[5],{K::OP_ASS,P::Count,P::Precision})||
           !render_var(a,b[8],P::Alphabet,{P::Select,P::Upper,"@0123456789ABCDEF","@0123456789abcdef"}))return false;
        const auto* loop=expansion_block(render_loop(a,b[9],true),2);
        return loop&&render_statement(a,(*loop)[0],{K::OP_ASS,P::At,P::Text,P::Index,
                                                    P::At,P::Alphabet,K::OP_AMP,P::Significand,"15"})&&
            render_statement(a,(*loop)[1],{K::OP_RSHIFTASS,P::Significand,"4"})&&
            render_statement(a,b[10],{K::OP_ASS,P::Size,K::OP_PLUS,P::Count,"1"})&&
            render_statement(a,b[11],{P::Trim})&&render_statement(a,b[12],{
                K::OP_ASS,P::Places,P::Select,K::OP_GE,P::Precision,"0",P::Width,P::Precision,
                P::Width,K::OP_MINUS,P::Size,"1"});
    }

    bool render_decode(RenderFrame& a,const Stmt* stmt) {
        using P=Render;using K=TokenKind;
        if(!stmt||stmt->kind!=StmtKind::If||stmt->selection_init)return false;
        const auto& branch=static_cast<const IfStmt&>(*stmt);
        const bool extended=a.entry==&formatting_.entries[1];
        if(!branch.is_constexpr||branch.constexpr_value!=(a.entry?extended?2:1:0)||branch.consteval_kind!=IfStmt::Consteval::None||
           branch.condition.declaration||!render_expr(a,branch.condition.expression,{K::OP_EQ,P::Capacity,"11520"})||
           !expansion_block(branch.then_branch,9)||!expansion_block(branch.else_branch,9))return false;
        const auto& x=static_cast<const CompoundStmt&>(*branch.then_branch).items;
        const auto& y=static_cast<const CompoundStmt&>(*branch.else_branch).items;
        if((!a.entry||extended)&&(!render_var(a,x[0],P::RawExponent,{K::OP_AMP,P::RawSign,"0x7fff"})||
           !render_statement(a,x[1],{K::OP_ASS,P::Negative,K::OP_NE,K::OP_AMP,P::RawSign,"0x8000","0"})||
           !render_statement(a,x[2],{K::OP_ASS,P::Significand,P::RawBits})||
           !render_var(a,x[3],P::Unit,{K::OP_LSHIFT,P::Wide,"1","63"})||
           !render_statement(a,x[4],{K::OP_ASS,P::Special,K::OP_EQ,P::RawExponent,"0x7fff"})||
           !render_statement(a,x[5],{K::OP_ASS,P::Nan,K::OP_NE,P::Significand,P::Unit})||
           !render_statement(a,x[6],{K::OP_ASS,P::Near,K::OP_LAND,K::OP_GT,P::RawExponent,"1",
                                     K::OP_EQ,P::Significand,P::Unit})||
           !render_statement(a,x[7],{K::OP_ASS,P::Scale,K::OP_MINUS,K::OP_MINUS,
                                     P::Select,P::RawExponent,P::RawExponent,"1","16383","63"})||
           !render_statement(a,x[8],{K::OP_ASS,P::Digits,"21"})))return false;
        // Both arms are mandatory in the pattern. Only the selected
        // arm receives semantic facts in the concrete specialization.
        if(a.entry&&extended)return true;
        if(!render_var(a,y[0],P::Binary,{P::Value})||
           !render_statement(a,y[1],{K::OP_ASS,P::Negative,P::NegativeFn})||
           !render_statement(a,y[2],{K::OP_ASS,P::Special,P::Not,P::FiniteFn})||
           !render_statement(a,y[3],{K::OP_ASS,P::Nan,K::OP_GT,P::MagnitudeFn,P::InfinityFn}))return false;
        const auto* is_hex=render_if(a,y[4],{K::OP_LAND,P::Not,P::Special,K::OP_EQ,P::Style,P::HexStyle});
        const auto* b=is_hex?expansion_block(is_hex->then_branch,2):nullptr;
        return b&&render_statement(a,(*b)[0],{P::Hex,P::Binary,P::Precision,P::Upper})&&render_exit((*b)[1])&&
            render_statement(a,y[5],{K::OP_ASS,P::Significand,P::MantissaFn})&&
            render_statement(a,y[6],{K::OP_ASS,P::Near,K::OP_LAND,K::OP_GT,P::ExponentFn,"1",
                                      K::OP_EQ,P::Significand,P::ImplicitFn})&&
            render_statement(a,y[7],{K::OP_ASS,P::Scale,P::ScaleFn})&&
            render_statement(a,y[8],{K::OP_ASS,P::Digits,P::MaxDigits});
    }
    bool render_special(RenderFrame& a,const Stmt* stmt) {
        using P=Render;using K=TokenKind;
        const auto* branch=render_if(a,stmt,{P::Special});
        const auto* b=branch?expansion_block(branch->then_branch,5):nullptr;
        return b&&render_var(a,(*b)[0],P::Label,{P::Select,P::Nan,P::Select,P::Upper,"@NAN","@nan",
                                                 P::Select,P::Upper,"@INF","@inf"})&&
            render_statement(a,(*b)[1],{K::OP_ASS,P::Alternate,P::False})&&
            render_statement(a,(*b)[2],{K::OP_ASS,P::Split,K::OP_ASS,P::Size,"3"})&&
            render_statement(a,render_loop(a,(*b)[3],false),{K::OP_ASS,P::At,P::Text,P::Index,
                                                              P::At,P::Label,P::Index})&&render_exit((*b)[4]);
    }
    bool render_strip(RenderFrame& a,const Stmt* stmt,bool up) {
        using P=Render;using K=TokenKind;
        if(!stmt||stmt->kind!=StmtKind::While||stmt->selection_init)return false;
        const auto& w=static_cast<const ConditionalLoopStmt&>(*stmt);
        if(w.condition.declaration||!render_statement(a,w.body,{P::Dec,P::Count}))return false;
        if(up)return render_expr(a,w.condition.expression,{K::OP_LAND,P::Count,K::OP_EQ,P::At,P::Text,
                                                            K::OP_MINUS,P::Count,"1","'9'"});
        return render_expr(a,w.condition.expression,{K::OP_LAND,K::OP_GT,P::Count,"1",K::OP_EQ,
                                                    P::At,P::Text,K::OP_MINUS,P::Count,"1","'0'"});
    }
    bool render_shortest(RenderFrame& a,const Stmt* stmt) {
        using P=Render;using K=TokenKind;
        const auto* b=expansion_block(stmt,6);
        if(!b||!render_var(a,(*b)[0],P::Keep,{P::Shortest,P::Mantissa,P::Significand,P::Scale,P::Near,P::Digits})||
           !render_var(a,(*b)[1],P::Count,{P::Select,K::OP_LT,P::Keep,"0",P::Minus,P::Keep,P::Keep})||
           !render_var(a,(*b)[2],P::Point,{P::Split}))return false;
        const auto* up=render_if(a,(*b)[3],{K::OP_LT,P::Keep,"0"},true);
        const auto* positive=up?expansion_block(up->then_branch,2):nullptr;
        if(!positive||!render_strip(a,(*positive)[0],true)||!render_strip(a,up->else_branch,false))return false;
        const auto* empty=render_if(a,(*positive)[1],{P::Not,P::Count});
        const auto* carry=empty?expansion_block(empty->then_branch,2):nullptr;
        if(!carry||!render_statement(a,(*carry)[0],{P::Inc,P::Point})||
           !render_statement(a,(*carry)[1],{K::OP_ASS,P::Count,"1"}))return false;
        const auto* general=render_if(a,(*b)[4],{K::OP_EQ,P::Style,P::GeneralStyle},true);
        if(!general||!render_statement(a,general->then_branch,{K::OP_ASS,P::Scientific,K::OP_LOR,
                                  K::OP_LE,P::Point,P::Minus,"4",K::OP_GT,P::Point,"6"}))return false;
        const auto* normal=render_if(a,general->else_branch,{K::OP_EQ,P::Style,P::Default});
        const auto* outer=normal?expansion_block(normal->then_branch,1):nullptr;
        const auto* choose=outer?expansion_block((*outer)[0],3):nullptr;
        if(!choose||!render_var(a,(*choose)[0],P::ShortLength,{K::OP_PLUS,K::OP_PLUS,P::Count,
                       K::OP_NE,P::Count,"1",P::DefaultLength,K::OP_MINUS,P::Point,"1"})||
           !render_var(a,(*choose)[1],P::FixedLength,{P::Select,K::OP_GE,P::Split,P::Size,P::Split,
                P::Select,K::OP_LE,P::Point,"0",K::OP_PLUS,K::OP_MINUS,"2",P::Point,P::Count,
                P::Select,K::OP_GE,P::Point,P::Count,P::Point,K::OP_PLUS,"1",P::Count})||
           !render_statement(a,(*choose)[2],{K::OP_ASS,P::Scientific,K::OP_LT,P::ShortLength,P::FixedLength}))
            return false;
        const auto* cut=render_if(a,(*b)[5],{K::OP_LOR,P::Scientific,K::OP_LT,P::Split,P::Size});
        return cut&&render_statement(a,cut->then_branch,{P::Cut,P::Select,K::OP_LT,P::Keep,"0",
                                                         P::Minus,P::Keep,P::Keep,K::OP_LT,P::Keep,"0"});
    }
    bool render_precision(RenderFrame& a,const Stmt* stmt) {
        using P=Render;using K=TokenKind;
        const auto* shortest=render_if(a,stmt,{K::OP_LT,P::Precision,"0"},true);
        if(!shortest||!render_shortest(a,shortest->then_branch))return false;
        const auto* fixed=render_if(a,shortest->else_branch,{K::OP_EQ,P::Style,P::FixedStyle},true);
        const auto* sci=fixed?render_if(a,fixed->else_branch,{P::Scientific},true):nullptr;
        if(!sci||!expansion_block(fixed->then_branch,1)||!expansion_block(sci->then_branch,1))return false;
        const auto* b=expansion_block(sci->else_branch,3);
        const auto* zero=b?render_if(a,(*b)[0],{P::Not,P::Precision}):nullptr;
        return zero&&render_statement(a,static_cast<const CompoundStmt&>(*fixed->then_branch).items[0],
                                      {P::Round,K::OP_PLUS,P::Large,P::Split,P::Precision})&&
            render_statement(a,static_cast<const CompoundStmt&>(*sci->then_branch).items[0],
                             {P::Round,K::OP_PLUS,P::Large,P::Precision,"1"})&&
            render_statement(a,zero->then_branch,{K::OP_ASS,P::Precision,"1"})&&
            render_statement(a,(*b)[1],{P::Round,P::Precision})&&render_statement(a,(*b)[2],{
                K::OP_ASS,P::Scientific,K::OP_LOR,K::OP_LE,P::Split,P::Minus,"4",K::OP_GT,P::Split,P::Precision});
    }
    bool render_places(RenderFrame& a,const Stmt* first,const Stmt* last) {
        using P=Render;using K=TokenKind;
        const auto* sci=render_if(a,first,{P::Scientific});
        const auto* x=sci?expansion_block(sci->then_branch,3):nullptr;
        if(!x||!render_statement(a,(*x)[0],{K::OP_ASS,P::Exponent,K::OP_MINUS,P::Split,"1"})||
           !render_statement(a,(*x)[1],{K::OP_ASS,P::Split,"1"})||
           !render_statement(a,(*x)[2],{K::OP_ASS,P::Mark,P::Select,P::Upper,"'E'","'e'"}))return false;
        const auto* exact=render_if(a,last,{K::OP_LAND,K::OP_GE,P::Precision,"0",K::OP_LOR,
                         K::OP_EQ,P::Style,P::FixedStyle,K::OP_EQ,P::Style,P::ScientificStyle},true);
        if(!exact||!render_statement(a,exact->then_branch,{K::OP_ASS,P::Places,P::Width,P::Precision}))return false;
        const auto* alt=render_if(a,exact->else_branch,{K::OP_LAND,K::OP_LAND,P::Alternate,
                                   K::OP_EQ,P::Style,P::GeneralStyle,K::OP_GE,P::Precision,"0"},true);
        if(!alt||!render_statement(a,alt->then_branch,{K::OP_ASS,P::Places,P::Width,K::OP_MINUS,
                                                     P::Large,P::Precision,P::Split}))return false;
        const auto* extra=render_if(a,alt->else_branch,{K::OP_GT,P::Size,P::Split});
        return extra&&render_statement(a,extra->then_branch,{K::OP_ASS,P::Places,P::Width,K::OP_MINUS,
                                                          P::Size,P::Split});
    }
    bool render_alias(RenderFrame& a,const Stmt* s) {
        if(!s||s->selection_init)return false;
        const auto* d=iterator_declaration(s,DeclKind::Alias);
        if(!d)return false;
        const auto& alias=static_cast<const AliasDecl&>(*d);
        const auto* b=alias.declared;
        const auto* p=HeadOf(a.entry?a.entry->ctor:a.function)->parameters[1];
        if(!b||alias.attributes||!alias.name||b->name!=alias.name||b->kind!=BindingKind::TypeAlias||
           b->aligned_alias||b->hidden||b->invisible||b->introduced_by_using||!b->declared_in||
           b->declared_in->kind!=ScopeKind::Block||!enclosing_scope(a.function->scope,b->declared_in)||
           !b->entity||b->entity->kind!=EntityKind::Typedef||b->entity->owner!=b->declared_in||
           !same_type(b->type,a.entry?fp_style()->type:p->type)||!expected_param_name(transform_name(alias.type),p->name))return false;
        const auto* entry=graph_.names.find(b->declared_in,b->name);
        if(!entry||entry->value||entry->type!=b||graph_.names.find(a.function->scope,b->name)||
           graph_.names.find(a.entry?a.entry->ctor->template_parameters:a.function->template_parameters,b->name)||graph_.names.find(formatting_.primary->scope,b->name)||
           graph_.names.find(formatting_.primary->owner,b->name))return false;
        a.style=b->name;
        return true;
    }
    bool render_constructor(const Decl* d,const FunctionEntity* hex) {
        using P=Render;using K=TokenKind;
        if(!d||d->kind!=DeclKind::Template)return false;
        const auto& t=static_cast<const TemplateDecl&>(*d);
        if(!t.declaration||t.declaration->kind!=DeclKind::SpecialMember)return false;
        const auto& x=static_cast<const SpecialMemberDecl&>(*t.declaration);
        RenderFrame a;
        a.hex=hex;
        if(x.attributes||!x.definition||x.initializer||x.specifiers.size!=1||
           !search_word(x.specifiers[0],K::KW_CONSTEXPR)||
           !render_method(a,x.declared,x.declarator,x.body,x.location,5)||x.name!=x.declarator->name||
           !render_parameters(a,t,true))return false;
        return render_ctor_body(a,x.body);
    }
    bool render_ctor_body(RenderFrame& a,const FunctionBody& body) {
        using P=Render;using K=TokenKind;
        if(!expansion_block(body.body,11)||!body.ctor_initializer||
           body.ctor_initializer->initializers.size!=1)return false;
        const auto& first=body.ctor_initializer->initializers[0];
        if(first.braced||first.pack||first.list||first.arguments.size!=1||
           !expected_param_name(first.name,emit_.declarations.get(EmitSlot::Alternate)->name)||
           !render_expr(a,first.arguments[0],{P::Alt}))return false;
        const auto& b=body.body->items;
        return render_alias(a,b[0])&&render_var(a,b[1],P::Significand,{})&&
            render_var(a,b[2],P::Scale,{})&&render_var(a,b[2],P::Digits,{})&&
            render_var(a,b[3],P::Near,{})&&render_var(a,b[3],P::Nan,{})&&
            render_decode(a,b[4])&&render_special(a,b[5])&&
            render_statement(a,b[6],{P::Expand,P::Mantissa,P::Significand,P::Scale})&&
            render_var(a,b[7],P::Scientific,{K::OP_EQ,P::Style,P::ScientificStyle})&&
            render_precision(a,b[8])&&render_places(a,b[9],b[10]);
    }
    bool representation_body(const ClassEntity* c,const ClassSpecifier& w) {
        if(!fp_binary()||!fp_binary()->templ||!fp_binary()->templ->definition||
           fp_binary()->templ->definition->members.size!=15||!fp_shortest()||!fp_style()||
           !fp_style()->definition||fp_style()->definition->enumerators.size!=5||!fp_exp_length()||
           !expansion_.primary||!bits_.width||fp_binary()->owner!=c->owner||
           fp_style()->owner!=c->owner||fp_exp_length()->owner!=c->owner||fp_shortest()->owner!=c->owner||
           expansion_.primary->owner!=c->owner)return false;
        RenderFrame a;
        return render_length(w.members[5])&&render_hex(a,w.members[7])&&
            render_constructor(w.members[8],a.function);
    }

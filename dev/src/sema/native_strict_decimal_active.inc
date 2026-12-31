// SPDX-License-Identifier: Apache-2.0
// Selected, but not emitted, spelling helpers. A caller must enroll
// its own checked local and call expression. Check both the cloned
// member bodies and the raw observations before projecting those edges.
    struct RenderAudit {
        std::vector<Analyzer::NativeFunctionUse> edges;
        std::unordered_map<const ClassEntity*,unsigned> forms;
        ViewSet methods,keys,clients,embedded,copies;
        bool enrolling=false,finished=false;
    } rendering_;

    unsigned render_binary_forms(const ClassEntity* c) const {
        const auto pos=rendering_.forms.find(c);
        return pos==rendering_.forms.end()?0:pos->second;
    }
    bool render_binary_use(const ClassEntity* c,const Type* arg) {
        const auto* t=c?c->templ:nullptr;
        if(!t||!fp_binary()||t->role!=TemplateRole::Specialization||t->pattern!=fp_binary()||
           t->argument_count!=1||!t->arguments||!checked_type(arg)||arg->cv||
           !same_type(t->arguments[0],arg)||t->explicit_specialization||t->explicit_instantiation||
           t->extern_instantiation||t->partial||t->partials||t->definition||
           t->alias_stand_in||c->name!=fp_binary()->name||c->owner!=fp_binary()->owner)return false;
        if(t->dependent) {
            if(!t->primary_arguments||arg->kind!=TypeKind::TemplateParameter||c->complete||c->scope||
               t->definition_state!=FactState::NotStarted)return false;
        }else if(t->primary_arguments||!c->complete||!c->scope||t->definition_state!=FactState::Done||
                 arg->kind!=TypeKind::Fundamental||
                 (arg->fundamental!=FundamentalType::Float&&arg->fundamental!=FundamentalType::Double))return false;
        return ++rendering_.forms[c]<=5;
    }
    static bool render_same(const Analyzer::NativeFunctionUse& a,const Analyzer::NativeFunctionUse& b) {
        return a.call&&b.call&&a.caller==b.caller&&a.target==b.target&&a.expression==b.expression;
    }
    bool render_observed(const Analyzer::NativeFunctionUse& edge) const {
        for(const auto& known:rendering_.edges)if(render_same(known,edge))return true;
        return false;
    }
    unsigned render_calls(const FunctionEntity* callee) const {
        unsigned n=0;
        for(const auto& known:rendering_.edges)if(known.target==callee)++n;
        return n;
    }
    bool render_edge(const FunctionEntity* caller,const FunctionEntity* target,const Expr* e,bool embedded=false) {
        if(!caller||!target||!target->odr_use_observations||target->odr_use_observations==UINT8_MAX||
           target->deleted||target->used||target->is_virtual||target->contracts||
           target->constructor!=(e==nullptr)||rendering_.edges.size()>=66||rendering_.finished)return false;
        if(e&&(!e->facts||e->facts->entity!=target||!(e->facts->flags&kDirectCall)))return false;
        const Analyzer::NativeFunctionUse use{caller,target,true,e};
        // The repeated round calls have distinct expression identities.
        // A constructor has no CallExpr, so each owner may supply just
        // one use of any given constructor.
        if(render_observed(use))return false;
        rendering_.edges.push_back(use);
        if(embedded)rendering_.embedded.insert(target);
        return true;
    }
    // Each class template instantiation first rebinds the member
    // templates. Only a later call can select their concrete methods.
    bool render_common(const FunctionEntity* f,const ClassEntity* c,const FunctionEntity* p) {
        if(!f||!p||!p->name||f->name!=p->name||f->owner!=c->scope||
           !f->defined||!f->member||!f->has_implicit_object()||f->is_static||!f->is_constexpr||
           f->is_consteval||f->is_virtual||f->implicit||f->deleted||f->defaulted||f->used||
           f->constructor!=p->constructor||f->destructor||f->nothrow||f->noexcept_pending||
           !f->is_inline||!f->inline_member||f->always_inline||f->c_linkage||f->explicit_object||
           f->explicit_instantiation||f->explicit_specialization||f->extern_instantiation||f->contracts||
           f->constraint_predicate||f->noreturn||f->naked||f->gnu_inline||f->overloadable||f->unavailable||
           graph_.asm_label(f)||graph_.symbol_attributes(f)||!explicit_abi_supported(f)||
           f->definition_location!=p->definition_location||!f->parameters||
           f->parameters->parameters.size!=p->type->param_count||f->parameters->has_defaults!=p->constructor||
           bool(f->default_arguments)!=p->constructor||!f->body||!f->body->body||
           f->body->try_block||f->body->reserved_call||bool(f->body->ctor_initializer)!=p->constructor)
            return false;
        const auto* t=f->type;
        return checked_type(t)&&t->kind==TypeKind::Function&&!t->cv&&!t->variadic&&
            t->param_count==p->type->param_count&&t->function_cv==p->type->function_cv&&
            (!t->param_count||t->params)&&same_type(t->element,p->type->element);
    }
    const FunctionEntity* render_member_binding(const ClassEntity* c,const FunctionEntity* p,
                                               const Binding* fixed) {
        if(!p||!p->name)return nullptr;
        const auto* item=graph_.names.find(c->scope,p->name);
        const auto* b=item?item->value:nullptr;
        const auto* f=b?function(b):nullptr;
        if(!b||(fixed&&b!=fixed)||!item->functions||item->functions->next||item->functions->binding!=b||
           b->name!=p->name||b->access!=Access::Public||b->declared_in!=c->scope||!binding_identity(b)||
           b->hidden||b->invisible||b->introduced_by_using||!render_common(f,c,p)||PatternOf(f)!=p||
           f->primary||ArgumentsOf(f)||!same_type(b->type,f->type))return nullptr;
        if(fixed)return !f->template_parameters&&f->parameters==p->parameters&&same_type(f->type,p->type)?f:nullptr;
        const auto* h=HeadOf(f);
        if(!f->templated||f->instantiated||!f->template_parameters||f->template_parameters->parent!=c->scope||
           f->instantiation!=FactState::NotStarted||f->definition_demanded||f->demands||
           f->demand_node||f->odr_use_observations||f->body->body!=p->body->body||
           !h||!h->parameters||h->count!=HeadOf(p)->count||h->trailing_pack!=h->count||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h))return nullptr;
        for(unsigned i=0;i<h->count;++i) {
            const auto* a=h->parameters[i];
            const auto* first=HeadOf(p)->parameters[i];
            if(!a||a==first||a->owner!=f->template_parameters||a->name!=first->name||
               a->depth+1!=first->depth||a->canonical==first->canonical||!checked_type(a->type))return nullptr;
            if(f->constructor&&!same_type(f->type->params[i],a->type))return nullptr;
        }
        for(unsigned i=h->count;i<f->type->param_count;++i)
            if(!same_type(f->type->params[i],p->type->params[i]))return nullptr;
        if(!f->constructor) {
            const auto* arg=f->type->params[0];
            if(!checked_type(arg)||arg->kind!=TypeKind::Class||arg->cv||
               !render_binary_use(ClassOf(arg),h->parameters[0]->type))return nullptr;
        }
        return f;
    }
    bool render_members(FormatEntry& entry,const Binding* b) {
        const auto* c=entry.instance;
        for(unsigned i=3;i<10;++i) {
            const auto* field=entry.frame.fields[i];
            if(!field||!emit_initial(field->member_initializer,static_cast<EmitSlot>(i)))return false;
        }
        if(!b||b->next||!formatting_.full||c->default_constructor)return false;
        const auto& members=formatting_.primary->templ->definition->members;
        const auto& x=static_cast<const FunctionDecl&>(*members[5]);
        const auto& y=static_cast<const TemplateDecl&>(*members[7]);
        const auto& z=static_cast<const TemplateDecl&>(*members[8]);
        entry.length=render_member_binding(c,function(x.declared),b);
        entry.hex=render_member_binding(c,function(static_cast<const FunctionDecl&>(*y.declaration).declared),nullptr);
        entry.ctor=render_member_binding(c,function(static_cast<const SpecialMemberDecl&>(*z.declaration).declared),nullptr);
        return entry.length&&entry.hex&&entry.ctor;
    }
    bool render_specialization(const SpecializationKey& key,const Entity* e) {
        if(!formatting_.full||!key.primary)return true;
        for(const auto& entry:formatting_.entries) {
            if(key.primary!=entry.ctor&&key.primary!=entry.hex)continue;
            if(!e||e->kind!=EntityKind::Function)return false;
            const auto* f=static_cast<const FunctionEntity*>(e);
            return rendering_.methods.contains(f)&&f->primary==key.primary&&key.count==(f->constructor?2u:1u)&&
                key.arguments==ArgumentsOf(f)&&rendering_.keys.insert(f).second;
        }
        return true;
    }
    bool render_value(const Expr* e,const FunctionEntity* copy=nullptr) {
        const auto* facts=e?e->facts:nullptr;
        if(!facts||!checked_type(facts->type)||e->explicit_c_extension||e->adl_only||
           (facts->flags&~uint32_t(kImplicitThis|kImplicit|kDependentUse|kValueDependentUse|
                                   kFolded|kStaticConstant|kNullLiteral)))return false;
        const auto* cv=facts->conversion;
        if(!cv)return !copy;
        if(cv->constructor!=copy||cv->after||bool(cv->argument)!=bool(copy)||cv->temporary||cv->ambiguous||
           cv->rvalue_reference||cv->initializer_list||cv->array_list)return false;
        if(copy) {
            const auto* ref=cv->argument;
            if(ref->form!=ConversionForm::Reference||ref->argument||ref->constructor||ref->after||
               ref->temporary||ref->rvalue_reference||ref->ambiguous||ref->first!=LvalueTransform::None||
               ref->second!=ValueConversion::None||!same_type(ref->target,copy->type->params[0])||
               !same_type(ref->result,ref->target->element)||ref->result->cv!=kConst||
               cv->first!=LvalueTransform::None||cv->second!=ValueConversion::None||
               !same_type(cv->target,facts->type)||!same_type(cv->result,facts->type))return false;
        }
        if(cv->form==ConversionForm::Reference)
            return !copy&&cv->first==LvalueTransform::None&&cv->second==ValueConversion::None&&
                facts->category==ValueCategory::LValue&&checked_type(cv->target)&&
                cv->target->kind==TypeKind::LValueReference&&same_type(cv->target->element,cv->result)&&
                same_type(cv->target->element->unqualified,facts->type->unqualified);
        if(cv->form!=ConversionForm::Standard||cv->first==LvalueTransform::FunctionToPointer)return false;
        return cv->second==ValueConversion::None||cv->second==ValueConversion::IntegralPromotion||
            cv->second==ValueConversion::IntegralConversion||cv->second==ValueConversion::Boolean;
    }
    // Conditional string literals need not individually decay: the
    // selected array lvalue can decay at the outer expression.
    bool render_label(const Expr* e,const char* text) {
        const auto* f=e->facts;
        if(e->kind!=ExprKind::Literal||f->entity||f->flags||f->category!=ValueCategory::LValue||
           f->type->kind!=TypeKind::Array||!search_type(f->type->element,SearchType::Char))return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        if(l.bit_int||l.floating||l.imaginary||l.spelling.length>128)return false;
        std::vector<uint64_t> scratch;
        StringLiteralFacts meta{};
        const auto units=ReadStringCodeUnits(l,scratch,&meta);
        if(!units||meta.suffix_length||meta.element!=FundamentalType::Char||meta.units!=units.size()||
           units.size()!=f->type->bound||!units.size()||units[units.size()-1])return false;
        for(unsigned i=0;i+1<units.size();++i)if(!text[i]||units[i]!=unsigned(text[i]))return false;
        return !text[units.size()-1];
    }
    bool render_raw(const RenderFrame& f,const Expr* e,bool sign) {
        if(e->kind!=ExprKind::Member||f.entry!=&formatting_.entries[1])return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        const auto* c=ClassOf(f.actual);
        const auto* item=sign?c->members->next:c->members;
        const auto* v=item->variable;
        return e->facts->entity==v&&e->facts->category==ValueCategory::LValue&&
            m.op==TokenKind::OP_DOT&&writer_id(m.base,f.get(Render::Value),true)&&
            render_value(m.base)&&expected_param_name(m.member,v->name);
    }
    bool render_carrier(const Type* arg) {
        if(!checked_type(arg)||arg->cv||arg->kind!=TypeKind::Class)return false;
        const auto* c=ClassOf(arg);
        if(!c||!c->complete||c->templ||!c->scope||c->scope->entity!=c||c->base_count||c->bases||
           c->packed||c->has_conversion_functions||c->contains_volatile_or_union||c->user_declared_constructor||
           c->key!=TokenKind::KW_STRUCT||c->dynamic||c->layout!=FactState::Done||c->size!=16||
           c->alignment!=8||c->member_count!=2)return false;
        const auto* m=c->members;
        for(unsigned i=0;i<2;++i) {
            if(!m||m->offset!=i*64||m->ordinal!=i||m->packed||m->overlapping||m->bit_field||
               m->access!=Access::Public||!m->variable)return false;
            if(m->variable->kind!=EntityKind::Variable)return false;
            const auto* v=static_cast<const VariableEntity*>(m->variable);
            if(v->owner!=c->scope||!v->name||v->data_member!=m||v->bit_field||v->is_mutable||
               v->is_static||!v->member||!checked_type(v->type)||v->type->cv||
               v->type->kind!=TypeKind::Fundamental||(i?v->type->fundamental!=FundamentalType::UnsignedShortInt:
                                                    !same_type(v->type,expansion_.wide)))return false;
            m=m->next;
        }
        return !m;
    }
    bool render_read(RenderFrame& f,const Expr* e,Render p) {
        using P=Render;
        const auto* x=e->facts;
        if(p<P::End)return writer_id(e,f.get(p),true);
        if(p>=P::Mantissa&&p<=P::Negative)
            return (x->flags&kImplicitThis)&&writer_id(e,f.entry->frame.fields[3+unsigned(p)-unsigned(P::Mantissa)],true);
        if(p>=P::Text&&p<=P::Split) {
            if(e->kind!=ExprKind::Member)return false;
            const auto& m=static_cast<const MemberExpr&>(*e);
            const auto* v=f.entry->frame.fields[unsigned(p)-unsigned(P::Text)];
            return m.op==TokenKind::OP_DOT&&render_value(m.base)&&render_read(f,m.base,P::Mantissa)&&
                expected_param_name(m.member,v->name)&&x->entity==v&&x->category==ValueCategory::LValue;
        }
        if(p==P::Capacity) {
            const auto* id=formatting_.primary->templ->head->parameters[0]->name;
            const auto* scope=f.entry->instance->scope->parent;
            if(!scope||scope->kind!=ScopeKind::TemplateParameters||!unqualified_id(e,id)||!x->entity||
               x->entity->kind!=EntityKind::Enumerator||x->entity->name!=id||x->entity->owner!=scope)return false;
            const auto* a=static_cast<const EnumeratorEntity*>(x->entity);
            return !a->enumeration&&!a->value_dependent&&!a->extended_value&&(x->flags&kFolded)&&
                a->value.bits==x->value&&x->value==f.entry->instance->templ->arguments[0]->bound&&
                same_type(x->type,decimal_.size);
        }
        if(p==P::False)return emit_keyword(e,TokenKind::KW_FALSE);
        if(p>=P::FixedStyle&&p<=P::HexStyle) {
            const auto* n=expected_id(e);
            const auto& choice=fp_style()->definition->enumerators[1+unsigned(p)-unsigned(P::FixedStyle)];
            const auto* item=graph_.names.find(fp_style()->scope,choice.name);
            return n&&!n->global&&n->components.size==2&&n->components[0].identifier==f.style&&
                n->last().identifier==choice.name&&item&&item->value&&item->value->entity==x->entity&&
                x->entity&&same_type(x->type,fp_style()->type);
        }
        if(p==P::MaxDigits) {
            const auto* v=x->entity;
            if(!v||v->kind!=EntityKind::Variable||!v->owner||!v->owner->entity||
               v->owner->entity->kind!=EntityKind::Class||!(x->flags&kStaticConstant))return false;
            const auto* c=static_cast<const ClassEntity*>(v->owner->entity);
            const auto* n=expected_id(e);
            return n&&n->last().identifier==v->name&&numeric_read(e,v)&&
                c->templ&&c->templ->pattern==fp_traits_[1].family&&c->templ->argument_count==1&&
                c->templ->arguments&&same_type(c->templ->arguments[0],f.actual)&&
                fp_numeric_value(c,v->name,FpNumeric::MaxDigits10,f.actual->fundamental==FundamentalType::Float);
        }
        return (p==P::RawSign||p==P::RawBits)&&render_raw(f,e,p==P::RawSign);
    }
    bool render_binary_init(RenderFrame& a,const FunctionEntity* init) {
        const auto* d=fp_binary()->templ->definition->members[8];
        if(!d||d->kind!=DeclKind::SpecialMember||!init||!init->constructor||!init->definition_demanded||
           init->owner!=a.binary->scope||PatternOf(init)!=function(static_cast<const SpecialMemberDecl&>(*d).declared)||
           !checked_type(init->type)||init->type->param_count!=1||!init->type->params||
           !same_type(init->type->params[0],a.actual))return false;
        return render_edge(a.function,init,nullptr);
    }
    bool render_receiver(RenderFrame& f,const Expr* e,const FunctionEntity* target,bool mantissa) {
        if(e->kind!=ExprKind::Member||!(e->facts->flags&kBoundMember))return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        return m.op==TokenKind::OP_DOT&&expected_param_name(m.member,target->name)&&
            render_value(m.base)&&render_read(f,m.base,mantissa?Render::Mantissa:Render::Binary);
    }
    bool render_binary_call(RenderFrame& f,const Expr* e,Render p,const FunctionEntity* selected) {
        using P=Render;
        const unsigned index=p==P::FractionFn?2:p==P::ImplicitFn?4:p==P::InfinityFn?6:
            9+unsigned(p)-unsigned(P::NegativeFn);
        const auto* d=fp_binary()->templ->definition->members[index];
        if(!d||d->kind!=DeclKind::Function||!f.binary||!selected->definition_demanded||
           selected->owner!=f.binary->scope||
           PatternOf(selected)!=function(static_cast<const FunctionDecl&>(*d).declared))return false;
        if(p!=P::FractionFn&&p!=P::ImplicitFn)return render_receiver(f,e,selected,false);
        const auto* n=expected_id(e);
        return n&&n->components.size==2&&n->last().identifier==selected->name&&render_binary(f,n->components[0]);
    }
    bool render_copy(RenderFrame& f,const Expr* arg) {
        const auto* copy=f.binary?f.binary->copy_constructor:nullptr;
        if(!copy||!copy->constructor||!copy->implicit||!copy->trivial||copy->owner!=f.binary->scope||
           !copy->defined||!copy->nothrow||copy->demands||copy->definition_demanded||copy->body||
           !checked_type(copy->type)||copy->type->kind!=TypeKind::Function||copy->type->param_count!=1||
           !copy->type->params||!checked_type(copy->type->params[0])||
           copy->type->params[0]->kind!=TypeKind::LValueReference||
           !same_type(copy->type->params[0]->element->unqualified,f.binary->type)||
           !writer_id(arg,f.get(Render::Binary),true)||!render_value(arg,copy))return false;
        rendering_.copies.insert(copy);
        return render_edge(f.function,copy,nullptr,true);
    }
    bool render_selected(RenderFrame& f,const Expr* e,Render p,unsigned count,
                         const RenderTerm*& next,const RenderTerm* end) {
        using P=Render;
        const auto* target=writer_selected(e);
        const unsigned arity=count+unsigned(p==P::Expand||p==P::DefaultLength);
        if(!target||e->kind!=ExprKind::Call||!target->name||!checked_type(target->type)||
           target->type->kind!=TypeKind::Function||target->type->param_count!=arity||target->type->variadic||
           e->facts->category!=ValueCategory::PRValue||!same_type(e->facts->type,target->type->element)||
           (e->facts->flags&~uint32_t(kDependentUse|kValueDependentUse|kImplicit))!=
               (uint32_t(kDirectCall)|(p==P::Hex?uint32_t(kImplicitThis):0)))return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* name=call.callee;
        const auto* x=name?name->facts:nullptr;
        const auto* result=e->facts->conversion;
        if(result&&(result->form!=ConversionForm::Standard||result->temporary||result->ambiguous||
           result->constructor||result->argument||result->after||result->initializer_list))return false;
        if(!x||x->entity!=target||call.arguments.size!=count||name->adl_only||name->explicit_c_extension||
           (x->flags&~uint32_t(kBoundMember|kImplicitThis|kDependentUse|kValueDependentUse|kImplicit))||
           (x->conversion&&(x->conversion->form!=ConversionForm::Reference||x->conversion->temporary||
            x->conversion->ambiguous||x->conversion->constructor||x->conversion->after||x->conversion->argument)))
            return false;
        bool digits=false;
        unsigned first=0;
        if(p<P::Trim) {
            if(!render_binary_call(f,name,p,target))return false;
        }else if(p<=P::Round) {
            const unsigned role=p==P::Trim?0:p==P::Cut?2:3;
            if(!render_receiver(f,name,target,true)||target->owner!=ClassOf(f.entry->frame.fields[3]->type)->scope||
               !decimal_call(f.function,target,role))return false;
            digits=true;
        }else if(p==P::BitWidth) {
            if(!bits_.width||target->primary!=bits_.width||!ArgumentsOf(target)||
               !same_type(ArgumentsOf(target)[0],expansion_.wide)||!target->definition_demanded||
               !expected_id(name)||expected_id(name)->last().identifier!=bits_.width->name)return false;
        }else {
            if(!unqualified_id(name,target->name))return false;
            if(p==P::Hex) {
                if(!(x->flags&kImplicitThis)||!f.binary||target->primary!=f.entry->hex||!ArgumentsOf(target)||
                   !same_type(ArgumentsOf(target)[0],f.actual)||next==end||next->kind!=RenderTerm::Role||
                   next->part!=P::Binary||!render_copy(f,call.arguments[0])||!render_body(*f.entry,target))
                    return false;
                ++next;
                first=1;
            }else if(p==P::Expand||p==P::Shortest) {
                const auto* args=ArgumentsOf(target);
                const auto* cv=call.arguments[0]&&call.arguments[0]->facts?call.arguments[0]->facts->conversion:nullptr;
                if(!cv||cv->form!=ConversionForm::Reference||!target->type->params||!cv->target||
                   !same_type(cv->target,target->type->params[0])||cv->target->kind!=TypeKind::LValueReference||
                   cv->target->element->cv!=(p==P::Expand?0:kConst))return false;
                if(!args||args[0]!=f.entry->instance->templ->arguments[0]||!target->definition_demanded||
                   (p==P::Expand?target!=expansion_.instances[f.entry==&formatting_.entries[1]?1:0]:
                    target->primary!=fp_shortest()))return false;
            }else if(target!=fp_exp_length())return false;
        }
        if(!render_edge(f.function,target,e,digits))return false;
        for(unsigned i=first;i<count;++i)if(!render_term(f,call.arguments[i],next,end))return false;
        return true;
    }
    bool render_params(RenderFrame& a,const FunctionEntity* member) {
        using P=Render;
        const auto* f=a.function;
        const auto* b=f->scope->bindings;
        const auto* p=PatternOf(member);
        const auto* args=ArgumentsOf(f);
        const auto* signature=f->type;
        const auto* h=HeadOf(member);
        if(!args||!p||!h||!h->parameters||!checked_type(args[0])||args[0]->cv||
           f->parameters!=member->parameters||f->templated||f->template_parameters||PatternOf(f)||
           f->primary!=member||signature->param_count!=(f->constructor?5u:3u))return false;
        a.actual=args[0];
        a.type=h->parameters[0];
        const bool wide=a.entry==&formatting_.entries[1];
        if(wide) {
            if(!f->constructor||!render_carrier(a.actual))return false;
        }else if(a.actual->kind!=TypeKind::Fundamental||(a.actual->fundamental!=FundamentalType::Float&&
                 a.actual->fundamental!=FundamentalType::Double))return false;
        if(f->constructor&&!same_type(args[1],fp_style()->type))return false;
        for(unsigned i=0;i<signature->param_count;++i) {
            const auto* parameter=f->parameters->parameters[i];
            const auto* t=signature->params[i];
            const auto part=f->constructor?static_cast<P>(i):i==0?P::Binary:i==1?P::Precision:P::Upper;
            if(!parameter||!parameter->declarator||!b||!b->name||!checked_type(t)||t->cv||
               !exchange_parameter(f->scope,b,b->name,t)||!render_bind(a,part,b->entity)||
               !expected_param_name(parameter->declarator->name,b->name))return false;
            if(part==P::Binary) {
                if(parameter->specifiers.size!=1||!render_binary_type(a,parameter->specifiers[0],t))return false;
            }else if(!same_type(t,i<h->count?args[i]:p->type->params[i]))return false;
            if(f->constructor&&i) {
                const auto* def=f->default_arguments[i];
                const auto* init=parameter->default_argument;
                RenderFrame pattern;
                if(!def||def!=member->default_arguments[i]||!init||init->kind!=InitializerKind::Assign||
                   init->array_copy||!init->arguments.empty()||init->expression!=def||
                   (i==1?!render_empty(def):i==2?!render_expr(pattern,def,{P::Minus,"1"}):
                    !render_expr(pattern,def,{P::False})))return false;
            }else if(parameter->default_argument||(f->constructor&&f->default_arguments[0]))return false;
            b=b->next;
        }
        return !b;
    }
    bool render_body(const FormatEntry& entry,const FunctionEntity* f) {
        const bool length=f==entry.length;
        const auto* member=length?f:f&&f->constructor?entry.ctor:entry.hex;
        const auto* p=member?PatternOf(member):nullptr;
        if(!f||!p||!render_common(f,entry.instance,p)||!f->instantiated||!f->definition_demanded||
           !f->demand_node||!f->odr_use_observations||f->instantiation!=FactState::Done||
           !f->scope||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||f->scope->directives||
           f->body->body==p->body->body||f->unanalyzed_body||f->templated||f->template_parameters)return false;
        if(!rendering_.methods.insert(f).second)return true;
        RenderFrame a;
        a.function=f;
        a.entry=&entry;
        a.hex=entry.hex;
        if(length)return !f->scope->bindings&&render_length_body(a,f->body->body);
        if(!render_params(a,member))return false;
        if(!f->constructor)return render_hex_body(a,f->body->body);
        const auto* digits=ClassOf(entry.frame.fields[3]->type);
        return decimal_construct(f,digits)&&render_edge(f,digits->default_constructor,nullptr,true)&&
            render_ctor_body(a,*f->body);
    }
    // The outer proof is responsible for the exact local initializer,
    // the argument value and producer of the extended carrier. These
    // checks never authorize a conversion simply by its signature.
    bool render_enroll(const FunctionEntity* caller,const VariableEntity* local,const Expr* length_call) {
        if(rendering_.enrolling||rendering_.finished)return false;
        // A rejected attempt must never seed a later successful check.
        rendering_.enrolling=true;
        if(!formatting_.full||!caller||!caller->definition_demanded||!caller->scope||!local||
           !automatic(local)||!local->owner||!enclosing_scope(caller->scope,local->owner)||
           !checked_type(local->type)||local->type->kind!=TypeKind::Class||local->type->cv!=kConst||
           !local->constructor||rendering_.clients.size()>=3||!rendering_.clients.insert(caller).second)return false;
        const auto* c=ClassOf(local->type);
        const unsigned slot=c==formatting_.entries[1].instance?1:0;
        auto& entry=formatting_.entries[slot];
        if(!c||entry.instance!=c||!formatter_layout(entry,slot,true)||local->constructor->primary!=entry.ctor)
            return false;
        const auto* call=writer_call(length_call,0,entry.length);
        if(!call||call->callee->kind!=ExprKind::Member||call->callee->facts->entity!=entry.length||
           !same_type(call->facts->type,decimal_.size)||(call->facts->flags&(kOperatorCall|kImplicitThis)))return false;
        const auto* ref=call->callee->facts->conversion;
        if(!ref||ref->form!=ConversionForm::Reference||ref->constructor||ref->argument||ref->after||
           ref->temporary||ref->ambiguous||!same_type(ref->result,local->type))return false;
        const auto& m=static_cast<const MemberExpr&>(*call->callee);
        if(m.op!=TokenKind::OP_DOT||!writer_id(m.base,local,true)||!expected_param_name(m.member,entry.length->name)||
           !render_value(m.base)||!same_type(m.base->facts->type,local->type)||
           !render_edge(caller,entry.length,length_call)||!render_edge(caller,local->constructor,nullptr))return false;
        if(!render_body(entry,entry.length)||!render_body(entry,local->constructor))return false;
        rendering_.enrolling=false;
        return true;
    }
    bool render_complete() const {
        if(rendering_.enrolling)return false;
        if(rendering_.clients.empty())
            return rendering_.methods.empty()&&rendering_.edges.empty()&&rendering_.forms.empty();
        if(!rendering_.finished)return false;
        for(const auto* f:rendering_.methods)
            if(f->primary&&!rendering_.keys.contains(f))return false;
        return true;
    }
    bool render_finish() {
        if(rendering_.enrolling)return false;
        if(rendering_.clients.empty())return render_complete();
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||rendering_.finished||uses->size()>budget_||rendering_.methods.empty())return false;
        budget_-=uses->size();
        std::unordered_map<const FunctionEntity*,ViewSet> demands;
        auto pending=rendering_.edges;
        for(const auto& edge:*uses) {
            if(!rendering_.methods.contains(edge.caller)&&!rendering_.methods.contains(edge.target)&&
               !rendering_.copies.contains(edge.target))continue;
            bool found=false;
            for(auto& known:pending) {
                if(!step(UINT32_MAX))return false;
                if(!render_same(known,edge))continue;
                if(rendering_.methods.contains(edge.caller))demands[edge.caller].insert(edge.target);
                known=pending.back();
                pending.pop_back();
                found=true;
                break;
            }
            if(!found)return false;
        }
        if(!pending.empty())return false;
        for(const auto* node=graph_.root_demands;node;node=node->next)
            if(!step(UINT32_MAX)||rendering_.methods.contains(node->function)||
               rendering_.copies.contains(node->function))return false;
        for(const auto* f:rendering_.copies)if(f->odr_use_observations!=render_calls(f))return false;
        for(const auto* f:rendering_.methods)
            if(f->odr_use_observations!=render_calls(f)||!view_demand_list(f->demands,demands[f],false))return false;
        ViewSet proved;
        for(const auto* f:out_.dormant_decimal_methods)
            if(!step(UINT32_MAX)||!f||rendering_.methods.contains(f)||!proved.insert(f).second)return false;
        for(const auto* client:rendering_.clients)if(!proved.contains(client))return false;
        for(const auto& e:rendering_.edges)
            if(!rendering_.methods.contains(e.target)&&!rendering_.embedded.contains(e.target)&&
               !proved.contains(e.target))return false;
        for(const auto* f:rendering_.copies)out_.dormant_decimal_methods.push_back(f);
        for(const auto* f:rendering_.methods)out_.dormant_decimal_methods.push_back(f);
        rendering_.finished=true;
        return true;
    }

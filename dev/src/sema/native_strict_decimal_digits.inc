// SPDX-License-Identifier: Apache-2.0
// Syntax and semantic identities for fixed-capacity decimal work records.
// No assumption about the represented exponent or an arbitrary caller's
// bounds is valid here. Every actual use must stay in a closed set of
// independently checked, non-emitted bodies.
    struct DecimalLayout {
        const ClassEntity* instance=nullptr;
        const FunctionEntity* methods[4]{};
        const VariableEntity* fields[3]{};
    };
    struct DecimalDigits : DecimalLayout {
        const ClassEntity* primary=nullptr;
        const ClassEntity* dependent=nullptr;
        const Binding* aliases[2]{};
        const Type* size=nullptr;
        std::unordered_map<const ClassEntity*,DecimalLayout> layouts;
        std::unordered_map<const ClassEntity*,unsigned> formations;
        std::unordered_set<const ClassEntity*> keys;
        std::unordered_map<const FunctionEntity*,std::vector<const FunctionEntity*>> local,external;
        ViewSet constructors;
        ViewSet roots;
    } decimal_;

    // Prefix-ordered expression trees over bound roles, not spelling.
    // A complete tree consumes the exact operands and every operation.
    // Reuse the same trees on the pattern and each materialized body.
    enum class DigitOp {
        Text,Count,Point,Index,Raise,Zero,One,Low,High,Middle,Last,False,
        Trim,Up,Cut,ToInt,At,Dec,Inc,Not,Set,And,Or,Less,More,Equal,Plus,Minus,Bit
    };
    struct DigitFrame {
        const DecimalLayout& layout;
        const FunctionEntity* fn;
        const Entity* params[2]{};
        bool typed;
    };
    bool digit_expr(const DigitFrame& frame,const Expr* e,const DigitOp*& op,const DigitOp* end) {
        using X=DigitOp;
        using K=TokenKind;
        if(!e||op==end||!step(e->location)||e->explicit_c_extension||e->adl_only||
           bool(e->facts)!=frame.typed)return false;
        const auto* x=e->facts;
        while(e->kind==ExprKind::Paren) {
            e=static_cast<const ParenExpr*>(e)->inner;
            if(!e||!step(e->location)||e->facts!=x||e->adl_only||e->explicit_c_extension)return false;
        }
        const X code=*op++;
        const auto& d=frame.layout;
        if(code==X::Trim||code==X::Up||code==X::Cut) {
            unsigned index=unsigned(code)-unsigned(X::Trim);
            const auto* target=d.methods[index];
            if(!target||e->kind!=ExprKind::Call)return false;
            const auto* call=static_cast<const CallExpr*>(e);
            if(call->arguments.size!=index||!call->callee||bool(call->callee->facts)!=frame.typed||
               call->callee->kind!=ExprKind::Id||!unqualified_id(call->callee,target->name))return false;
            if(frame.typed) {
                const auto* cv=call->callee->facts->conversion;
                if(x->entity!=target||x->category!=ValueCategory::PRValue||
                   (x->flags&~uint32_t(kDependentUse|kValueDependentUse))!=(kDirectCall|kImplicitThis)||
                   call->callee->facts->entity!=target||!same_type(x->type,target->type->element)||
                   !cv||cv->form!=ConversionForm::Reference||cv->rank!=ConversionRank::Exact||cv->temporary||
                   cv->argument||cv->after||cv->constructor||cv->ambiguous||!cv->target||
                   cv->target->kind!=TypeKind::LValueReference||!cv->target->element||
                   cv->target->element->cv!=(index==1?kConst:0)||
                   !same_type(cv->target->element->unqualified,d.instance->type))return false;
                decimal_.local[frame.fn].push_back(target);
            }
            for(auto* a:call->arguments)if(!digit_expr(frame,a,op,end))return false;
            return true;
        }
        if(x) {
            const auto* cv=x->conversion;
            if(!checked_type(x->type)||(x->flags&~uint32_t(kNullLiteral|kImplicitThis|kDependentUse|kValueDependentUse))||
               bool(x->flags&kImplicitThis)!=(code<=X::Point)||
               (x->type->kind!=TypeKind::Fundamental&&code!=X::Text)||
               (cv&&(cv->form!=ConversionForm::Standard||cv->after||cv->argument||cv->constructor||
                     cv->ambiguous||cv->temporary)))return false;
        }
        if(code<=X::Raise) {
            const auto* role=code<=X::Point?static_cast<const Entity*>(d.fields[unsigned(code)]):
                frame.params[unsigned(code)-unsigned(X::Index)];
            if(!writer_id(e,role,frame.typed))return false;
            if(!x)return true;
            if(code==X::Text)return x->type->kind==TypeKind::Array&&x->type->bound==role->type->bound&&
                !x->type->runtime_array()&&search_type(x->type->element,frame.fn==d.methods[1]?
                                                       SearchType::Char:SearchType::PlainChar);
            return same_type(x->type->unqualified,role->type->unqualified);
        }
        if(x&&x->entity)return false;
        if(code==X::False)return emit_keyword(e,K::KW_FALSE);
        if(code<=X::Last) {
            const char* token=code==X::Zero?"0":code==X::One?"1":code==X::Low?"'0'":
                code==X::High?"'1'":code==X::Middle?"'5'":"'9'";
            return expected_literal(e,token);
        }
        if(code==X::ToInt) {
            if(e->kind!=ExprKind::FunctionalCast)return false;
            const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
            return cast.type.size==1&&search_word(cast.type[0],K::KW_INT)&&!cast.compound_type&&!cast.aggregate&&
                !cast.compound_storage&&!cast.compound_static&&!cast.compound_static_copy&&!cast.braced&&
                cast.arguments.size==1&&digit_expr(frame,cast.arguments[0],op,end);
        }
        if(code==X::At) {
            if(e->kind!=ExprKind::Subscript)return false;
            const auto& sub=static_cast<const SubscriptExpr&>(*e);
            return !sub.extended_subscript&&sub.multi_arguments.empty()&&digit_expr(frame,sub.base,op,end)&&
                digit_expr(frame,sub.index,op,end);
        }
        if(code==X::Inc||code==X::Dec||code==X::Not) {
            if(e->kind!=ExprKind::Unary)return false;
            const auto& v=static_cast<const UnaryExpr&>(*e);
            return !v.alternative&&v.op==(code==X::Inc?K::OP_INC:code==X::Dec?K::OP_DEC:K::OP_LNOT)&&
                digit_expr(frame,v.operand,op,end);
        }
        const auto token=code==X::Set?K::OP_ASS:code==X::And?K::OP_LAND:code==X::Or?K::OP_LOR:
            code==X::Less?K::OP_LT:code==X::More?K::OP_GT:code==X::Equal?K::OP_EQ:
            code==X::Plus?K::OP_PLUS:code==X::Minus?K::OP_MINUS:K::OP_AMP;
        const auto* b=expected_binary(e,token,code==X::Set?ExprKind::Assign:ExprKind::Binary);
        return b&&!b->alternative&&digit_expr(frame,b->left,op,end)&&digit_expr(frame,b->right,op,end);
    }
    bool digit_tree(const DigitFrame& frame,const Expr* e,std::initializer_list<DigitOp> tree) {
        auto* op=tree.begin();
        return digit_expr(frame,e,op,tree.end())&&op==tree.end();
    }
    bool digit_trim_loop(const DigitFrame& a,const Stmt* stmt,bool nines) {
        using X=DigitOp;
        if(!stmt||stmt->kind!=StmtKind::While||stmt->selection_init)return false;
        const auto& loop=static_cast<const ConditionalLoopStmt&>(*stmt);
        return !loop.condition.declaration&&digit_tree(a,loop.condition.expression,
            {X::And,X::More,X::Count,nines?X::Zero:X::One,X::Equal,
             X::At,X::Text,X::Minus,X::Count,X::One,nines?X::Last:X::Low})&&
            digit_tree(a,search_expr(loop.body),{X::Dec,X::Count});
    }
    bool digit_body(const DigitFrame& a,unsigned role) {
        using X=DigitOp;
        const auto& s=a.fn->body->body->items;
        if(s.size!=(role==2?3u:1u))return false;
        if(!role)return digit_trim_loop(a,s[0],false);
        if(role==1)return digit_tree(a,inert_return(s[0]),{
            X::Or,X::More,X::At,X::Text,X::Index,X::Middle,
                X::And,X::Equal,X::At,X::Text,X::Index,X::Middle,
                    X::Or,X::More,X::Count,X::Plus,X::Index,X::One,
                        X::And,X::Index,X::Bit,X::Minus,X::At,X::Text,X::Minus,X::Index,X::One,X::Low,X::One});
        if(role==3) {
            const auto* negative=emit_branch(s[0],true);
            const auto* shorten=negative?emit_branch(negative->else_branch):nullptr;
            return shorten&&digit_tree(a,negative->condition.expression,{X::Less,X::Index,X::Zero})&&
                digit_tree(a,search_expr(negative->then_branch),{X::Cut,X::Zero,X::False})&&
                digit_tree(a,shorten->condition.expression,{X::Less,X::Index,X::Count})&&
                digit_tree(a,search_expr(shorten->then_branch),{X::Cut,X::ToInt,X::Index,X::Up,X::ToInt,X::Index});
        }
        const auto* carry=emit_branch(s[1],true);
        const auto* adjust=carry?search_block(carry->then_branch,2):nullptr;
        const auto* empty=carry?emit_branch(carry->else_branch):nullptr;
        const auto* reset=empty?search_block(empty->then_branch,2):nullptr;
        const auto* extend=adjust?emit_branch(adjust->items[1],true):nullptr;
        const auto* first=extend?search_block(extend->then_branch,3):nullptr;
        return role==2&&first&&reset&&digit_tree(a,search_expr(s[0]),{X::Set,X::Count,X::Index})&&
            digit_tree(a,carry->condition.expression,{X::Raise})&&digit_trim_loop(a,adjust->items[0],true)&&
            digit_tree(a,extend->condition.expression,{X::Equal,X::Count,X::Zero})&&
            digit_tree(a,search_expr(first->items[0]),{X::Set,X::At,X::Text,X::Zero,X::High})&&
            digit_tree(a,search_expr(first->items[1]),{X::Set,X::Count,X::One})&&
            digit_tree(a,search_expr(first->items[2]),{X::Inc,X::Point})&&
            digit_tree(a,search_expr(extend->else_branch),{X::Inc,X::At,X::Text,X::Minus,X::Count,X::One})&&
            digit_tree(a,empty->condition.expression,{X::Not,X::Count})&&
            digit_tree(a,search_expr(reset->items[0]),{X::Set,X::Count,X::Set,X::Point,X::One})&&
            digit_tree(a,search_expr(reset->items[1]),{X::Set,X::At,X::Text,X::Zero,X::Low})&&
            digit_tree(a,search_expr(s[2]),{X::Trim});
    }
    bool decimal_method(DecimalLayout& layout,const Binding* b,const FunctionDecl& d,unsigned index) {
        using K=TokenKind;
        const auto* c=layout.instance;
        const auto* f=function(b);
        const bool typed=c!=decimal_.primary;
        const auto* p=typed?decimal_.methods[index]:f;
        const unsigned arity=index==3?1:index;
        const auto* t=f?f->type:nullptr;
        if(!p||!f||f->name!=p->name||!f->name||f->owner!=c->scope||!f->member||!f->has_implicit_object()||
           !f->is_constexpr||f->is_consteval||f->is_virtual||f->implicit||f->defaulted||f->deleted||
           f->constructor||f->destructor||!f->defined||!f->inline_member||!f->is_inline||f->nothrow||
           f->noexcept_pending||f->used||f->always_inline||f->gnu_inline||f->naked||f->unavailable||
           f->overloadable||f->noreturn||f->explicit_object||f->c_linkage||f->contracts||f->is_operator||
           f->templated||f->primary||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           f->instantiated!=typed||f->constraint_predicate||f->default_arguments||f->unanalyzed_body||
           f->definition_location!=d.location+1||!f->body||!f->body->body||f->body->try_block||
           f->body->ctor_initializer||f->body->reserved_call||!checked_type(t)||!explicit_abi_supported(f)||
           t->kind!=TypeKind::Function||t->cv||t->variadic||t->param_count!=arity||(arity&&!t->params)||
           t->function_cv!=(index==1?kConst:0)||!checked_type(t->element)||
           !f->parameters||f->parameters!=p->parameters||f->parameters->parameters.size!=arity||
           f->parameters->ellipsis||f->parameters->has_defaults||f->odr_use_observations==UINT8_MAX||
           f->definition_demanded!=(f->odr_use_observations!=0))return false;
        if(index==1?!search_type(t->element,SearchType::Bool):!IsVoid(t->element))return false;
        const auto* item=graph_.names.find(c->scope,f->name);
        if(!item||item->value!=b||!item->functions||item->functions->next||item->functions->binding!=b)return false;
        layout.methods[index]=f;
        if(typed) {
            if(PatternOf(f)!=p||!same_type(t,p->type))return false;
            if(!f->definition_demanded)return !f->scope&&f->instantiation==FactState::NotStarted&&
                !f->demands&&!f->last_demand&&!f->demand_node&&f->body->body==p->body->body;
            if(f->instantiation!=FactState::Done||f->body->body==p->body->body)return false;
        }else {
            if(d.declared!=b||!probe_name(d.declarator,b,c->scope,true)||d.attributes||
               !d.declarator->pointers.empty()||d.specifiers.size!=2||!search_word(d.specifiers[0],K::KW_CONSTEXPR)||
               !search_word(d.specifiers[1],index==1?K::KW_BOOL:K::KW_VOID)||f->body!=&d.body||
               f->definition_demanded||f->demand_node||f->demands||f->last_demand||f->templ||
               f->instantiation!=FactState::NotStarted)return false;
            const auto& suffix=d.declarator->suffixes[0];
            if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||
               suffix.qualifiers.size!=unsigned(index==1))return false;
            if(index==1&&(suffix.qualifiers[0].kind!=FunctionQualifierKind::Cv||
                          suffix.qualifiers[0].token!=K::KW_CONST))return false;
        }
        if(!f->scope||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||f->scope->directives)return false;
        DigitFrame frame{layout,f,{},typed};
        const auto* formal=f->scope->bindings;
        for(unsigned i=0;i<arity;++i) {
            const auto* param=f->parameters->parameters[i];
            if(!formal||!formal->name||!param||param->explicit_object||param->default_argument||
               !search_scalar_declarator(param->declarator)||!expected_param_name(param->declarator->name,formal->name)||
               !exchange_parameter(f->scope,formal,formal->name,t->params[i])||
               graph_.names.find(c->scope,formal->name))return false;
            const auto& spec=param->specifiers;
            if(index==3) {
                if(spec.size!=2||!search_word(spec[0],K::KW_LONG)||!search_word(spec[1],K::KW_LONG)||
                   !checked_type(formal->type)||formal->type->kind!=TypeKind::Fundamental||formal->type->cv||
                   formal->type->fundamental!=FundamentalType::LongLongInt)return false;
            }else if(spec.size!=1||!search_word(spec[0],i?K::KW_BOOL:K::KW_INT)||
                     !search_type(formal->type,i?SearchType::Bool:SearchType::Int))return false;
            frame.params[i]=formal->entity;
            formal=formal->next;
        }
        return !formal&&digit_body(frame,index);
    }
    bool decimal_array(const Declarator* d,const VariableEntity* v,const Type* argument) {
        const auto* t=v->type;
        if(!iterator_name(d,true)||!expected_param_name(d->name,v->name)||!checked_type(t)||t->kind!=TypeKind::Array||
           t->cv||t->runtime_array()||t->c_variably_modified||!search_type(t->element,SearchType::PlainChar))return false;
        if(argument)return !t->owner&&t->constant_array_bound()&&t->bound==argument->bound;
        const auto& s=d->suffixes[0];
        const auto* p=decimal_.primary->templ->head->parameters[0];
        if(s.kind!=DeclaratorSuffixKind::Array||s.array_cv||s.array_static||s.array_star||t->has_array_bound()||
           !t->owner||t->owner->kind!=TypeKind::TemplateParameter||!unqualified_id(s.bound,p->name)||
           !t->owner->entity||t->owner->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* placeholder=static_cast<const TemplateParameterEntity*>(t->owner->entity);
        return placeholder->named==p->canonical&&placeholder->expression==s.bound&&
            placeholder->expression_scope==decimal_.primary->scope&&
            element_lookup(decimal_.primary->scope,p->owner,p->name,s.bound->location);
    }
    static bool decimal_capacity(const Type* t) {
        return t&&t->kind==TypeKind::Value&&!t->cv&&!t->entity&&t->bound>=1&&t->bound<=16384;
    }
    bool decimal_record(DecimalLayout& layout,const Type* arg) {
        const auto* c=layout.instance;
        const auto* w=decimal_.primary->templ->definition;
        const bool typed=c!=decimal_.primary;
        if(!c->scope||!c->complete||c->name!=decimal_.primary->name||!c->scope->bindings||
           c->scope->kind!=ScopeKind::Class||c->scope->entity!=c||c->scope->directives||
           c->owner!=decimal_.primary->owner||c->key!=TokenKind::KW_STRUCT||c->anonymous||c->is_final||
           c->packed||c->pack||c->alignment_request||c->may_alias||c->dynamic||c->polymorphic||
           c->storage||c->inherits_constructors||c->user_declared_constructor||c->declared_copy_kinds||
           c->contains_volatile_or_union||c->dependent_bases||c->has_conversion_functions||c->bases||
           c->base_count||c->member_count!=3||!c->members_initialized||!checked_type(c->type)||
           c->type->kind!=TypeKind::Class||c->type->cv||ClassOf(c->type)!=c||c->type->transparent_union()||
           c->type->target!=target_model::Target::Linux)return false;
        if(c->layout!=FactState::NotStarted) {
            if(!typed||!arg||c->layout!=FactState::Done||c->alignment!=4||c->size!=((arg->bound+3)/4)*4+8)
                return false;
        }
        for(const auto* f:{c->copy_constructor,c->move_constructor,c->copy_assignment,c->move_assignment,c->destructor})
            if(f&&(f->owner!=c->scope||!f->implicit||!f->trivial||f->deleted||f->used||
                   f->odr_use_observations||f->definition_demanded||f->demands||f->demand_node))return false;
        auto* b=c->scope->bindings;
        auto* member=c->members;
        for(unsigned i=0;i<7;++i) {
            if(!b||!b->entity||!b->name||b->entity->name!=b->name||b->entity->owner!=c->scope||
               b->declared_in!=c->scope||b->access!=Access::Public||b->hidden||b->invisible||b->introduced_by_using||
               !same_type(b->entity->type,b->type)||!binding_identity(b))return false;
            const auto* decl=w->members[i<=1?i:i-1];
            if(!decl||!step(decl->location))return false;
            if(i<3) {
                if(decl->kind!=DeclKind::Simple||b->kind!=BindingKind::Variable||!member||member->variable!=b->entity||
                   member->packed||member->overlapping||member->bit_field||member->ordinal!=i||
                   member->access!=Access::Public||b->entity->kind!=EntityKind::Variable)return false;
                const auto& d=static_cast<const SimpleDecl&>(*decl);
                const auto* v=static_cast<const VariableEntity*>(b->entity);
                if(d.attributes||d.decomposition||d.specifiers.size!=1||d.declarators.size!=(i?2u:1u)||
                   !search_word(d.specifiers[0],i?TokenKind::KW_INT:TokenKind::KW_CHAR)||
                   !v->member||v->data_member!=member||v->alignment_request||v->is_static||v->bit_field||
                   v->is_mutable||v->is_thread_local||v->is_extern||v->constructor)return false;
                const auto& x=d.declarators[i==2];
                if(!emit_initial(x.initializer,static_cast<EmitSlot>(i)))return false;
                if(typed) {
                    if(v->name!=decimal_.fields[i]->name||!x.declared||x.declared->entity!=decimal_.fields[i])return false;
                    if(c->layout==FactState::Done&&member->offset!=(i?((arg->bound+3)/4+i-1)*32:0))return false;
                }else if(x.declared!=b||(i&&!probe_name(x.declarator,b,c->scope,false)))return false;
                if(i?!search_type(v->type,SearchType::Int):!decimal_array(x.declarator,v,arg))return false;
                layout.fields[i]=v;
                member=member->next;
            }else if(decl->kind!=DeclKind::Function||b->kind!=BindingKind::Function||
                     !decimal_method(layout,b,static_cast<const FunctionDecl&>(*decl),i-3))return false;
            b=b->next;
        }
        return !b&&!member;
    }
    bool decimal_template(const TemplateDecl& t,const Scope* owner) {
        if(decimal_.primary||!owner||owner->kind!=ScopeKind::Namespace||owner==graph_.global||owner->directives||
           summaries_||allocation_role_||grouped_observation_||analyzer_.c_source()||unexpected_enrolled_||
           expected_provider_witness_||!t.parameters||t.parameters->parameters.size!=1||TemplateConstraint(t)||
           !nttp_name(t.parameters->parameters[0])||!t.declaration||t.declaration->kind!=DeclKind::Class)return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->members.size!=6||!plain_name(w->name)||w->name->qualified()||
           w->attributes||w->storage||w->final||w->pack||w->has_base_clause||!w->bases.empty())return false;
        const auto* entry=graph_.names.find(owner,w->name->last().identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||entry->type!=tag||entry->value||!tag->entity||tag->entity->kind!=EntityKind::Class||
           !IsClassTemplate(tag)||tag->hidden||tag->invisible||tag->introduced_by_using||
           !isolated_at(owner,tag->ordinal)||!binding_identity(tag))return false;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        const auto* f=c->templ;
        if(!f||f->definition!=w||f->role!=TemplateRole::Template||f->pattern||f->partial||f->partials||
           f->partial_positions||f->alias_stand_in||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||c->owner!=owner||c->name!=tag->name||!c->scope||
           c->scope->parent!=f->definition_parameters||!sequence_head(t,f->head,owner,0,true,false,false)||
           f->head->parameters[0]->owner!=f->definition_parameters)return false;
        decimal_.primary=c;
        decimal_.instance=c;
        decimal_.size=f->head->parameters[0]->value_type;
        if(decimal_record(decimal_,nullptr))return true;
        // A failed candidate must never become a source for aliases or
        // member substitutions later in this translation unit.
        decimal_.primary=nullptr;
        decimal_.instance=nullptr;
        return false;
    }
    bool decimal_metadata(const ClassEntity* c) {
        if(!c||!c->templ||!decimal_.primary||c->owner!=decimal_.primary->owner||c->name!=decimal_.primary->name||
           c->key!=TokenKind::KW_STRUCT||!checked_type(c->type)||c->type->kind!=TypeKind::Class||
           c->type->cv||ClassOf(c->type)!=c)return false;
        const auto* m=c->templ;
        return m->pattern==decimal_.primary&&m->role==TemplateRole::Specialization&&!m->partial&&!m->partials&&
            !m->next_partial&&!m->partial_positions&&!m->head&&!m->definition&&!m->definition_parameters&&
            !m->alias_stand_in&&!m->explicit_instantiation&&!m->explicit_specialization&&!m->extern_instantiation&&
            m->argument_count==1&&m->arguments&&checked_type(m->arguments[0])&&m->dependent_repeats!=UINT8_MAX;
    }
    bool decimal_form(const ClassEntity* c,unsigned occurrences=1) {
        if(!decimal_metadata(c)||!occurrences||occurrences>255||!step(UINT32_MAX))return false;
        const auto* m=c->templ;
        if(m->dependent) {
            if(!m->primary_arguments||c->scope||c->complete||c->layout!=FactState::NotStarted||
               m->definition_state!=FactState::NotStarted||
               !value_parameter_identity(m->arguments[0],decimal_.primary->templ->head->parameters[0])||
               (decimal_.dependent&&decimal_.dependent!=c))return false;
            decimal_.dependent=c;
        }else {
            const auto* arg=m->arguments[0];
            if(m->primary_arguments||!decimal_capacity(arg)||!same_type(arg->element,decimal_.size)||
               (!c->complete&&(c->scope||c->layout!=FactState::NotStarted||
                               m->definition_state!=FactState::NotStarted)))return false;
        }
        auto& count=decimal_.formations[c];
        if(count>255-occurrences)return false;
        count+=occurrences;
        return true;
    }
    const DecimalLayout* decimal_layout(const ClassEntity* c) {
        if(!decimal_metadata(c)||!c->complete||c->templ->definition_state!=FactState::Done||
           c->templ->dependent||c->templ->primary_arguments)return nullptr;
        const auto* arg=c->templ->arguments[0];
        if(!decimal_capacity(arg)||!same_type(arg->element,decimal_.size))return nullptr;
        const auto prior=decimal_.layouts.find(c);
        if(prior!=decimal_.layouts.end())return &prior->second;
        DecimalLayout layout;
        layout.instance=c;
        if(!decimal_record(layout,arg))return nullptr;
        return &decimal_.layouts.emplace(c,layout).first->second;
    }
    bool decimal_instance(const SpecializationKey& key,const Entity* e) {
        if(!decimal_.primary||key.primary!=decimal_.primary)return true;
        if(!e||e->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(e);
        return decimal_metadata(c)&&key.arguments==c->templ->arguments&&key.count==1&&decimal_.keys.insert(c).second;
    }
    bool decimal_alias(const AliasDecl& d,const Scope* owner) {
        if(!decimal_.primary||owner!=decimal_.primary->owner||decimal_.aliases[1]||d.attributes||!d.name)return false;
        const auto* b=d.declared;
        const auto* n=invocation_name(d.type);
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !invoke_component(n->last(),1)||n->last().identifier!=decimal_.primary->name||
           !b||b->kind!=BindingKind::TypeAlias||b->dependent||b->declared_in!=owner||b->name!=d.name||
           b->aligned_alias||!b->entity||!binding_identity(b)||b->hidden||b->invisible||b->introduced_by_using||
           b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner||!isolated_at(owner,b->ordinal)||
           !checked_type(b->type)||b->type->kind!=TypeKind::Class||b->type->cv)return false;
        const auto* c=ClassOf(b->type);
        const auto& arg=n->last().arguments[0];
        const auto* name=graph_.names.find(owner,b->name);
        const unsigned slot=decimal_.aliases[0]?1:0;
        const unsigned capacity=slot?11520:792;
        if(!name||name->type!=b||name->value||arg.type||arg.pack||!expected_literal(arg.expression,slot?"11520":"792")||
           !decimal_metadata(c)||c->templ->specialization_location!=n->last().location||
           c->templ->arguments[0]->bound!=capacity||!decimal_form(c))return false;
        decimal_.aliases[slot]=b;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool decimal_trim(const FunctionEntity* caller,const FunctionEntity* trim) {
        return decimal_call(caller,trim,0);
    }
    bool decimal_construct(const FunctionEntity* caller,const ClassEntity* c) {
        const auto* f=c?c->default_constructor:nullptr;
        if(!caller||!f||!decimal_layout(c)||f->owner!=c->scope||!f->constructor||
           !f->implicit||!f->defined||!f->member||!f->is_inline||!f->nothrow||f->trivial||
           f->is_constexpr||f->defaulted||f->deleted||f->used||!f->demand_node||
           f->definition_demanded||f->demands||f->body||f->scope||f->definition_location||
           f->primary||f->templ||!f->odr_use_observations||!checked_type(f->type)||
           f->type->kind!=TypeKind::Function||f->type->param_count||f->type->variadic||
           !IsVoid(f->type->element))return false;
        const auto* m=c->members;
        for(unsigned i=0;i<3;++i) {
            if(!m||!m->variable||m->variable->kind!=EntityKind::Variable||
               !emit_initial(static_cast<const VariableEntity*>(m->variable)->member_initializer,
                             static_cast<EmitSlot>(i)))return false;
            m=m->next;
        }
        decimal_.constructors.insert(f);
        decimal_.external[caller].push_back(f);
        return true;
    }
    bool decimal_call(const FunctionEntity* caller,const FunctionEntity* trim,unsigned index) {
        if(!caller||!trim||!trim->owner||!trim->owner->entity||trim->owner->entity->kind!=EntityKind::Class)
            return false;
        const auto* layout=decimal_layout(static_cast<const ClassEntity*>(trim->owner->entity));
        if(!layout||index>=4||layout->methods[index]!=trim||!trim->definition_demanded)return false;
        decimal_.external[caller].push_back(trim);
        return true;
    }
    // A single, unused inline wrapper may force checking the entire
    // member chain. This never licenses passing a record to live code.
    bool decimal_root(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        using K=TokenKind;
        if(!decimal_.primary||!decimal_.aliases[1]||!owner||owner==graph_.global||
           !dormant_query_declaration(d,f,owner,1)||f->odr_use_observations||f->demand_node||f->definition_demanded||
           !explicit_abi_supported(f)||d.specifiers.size!=2||!search_word(d.specifiers[0],K::KW_INLINE)||
           !search_word(d.specifiers[1],K::KW_VOID)||!d.declarator->pointers.empty()||
           d.body.body->items.size!=1||!IsVoid(f->type->element))return false;
        const auto* p=f->parameters->parameters[0];
        const auto* arg=f->scope->bindings;
        if(!p||p->explicit_object||p->default_argument||p->specifiers.size!=1||p->specifiers[0].kind!=DeclSpecKind::Name||
           !arg||!arg->name||arg->next||!exchange_parameter(f->scope,arg,arg->name,f->type->params[0])||
           !cast_reference_declarator(p->declarator,K::OP_AMP,false,false)||
           !expected_param_name(p->declarator->name,arg->name)||arg->type->kind!=TypeKind::LValueReference)return false;
        const auto* n=p->specifiers[0].name;
        if(!plain_name(n)||n->typename_keyword||n->components.size<2||n->components.size>5||
           !element_namespace(owner,n,decimal_.primary->owner,n->components.size-1))return false;
        const auto* alias=decimal_.aliases[n->last().identifier==decimal_.aliases[0]->name?0:1];
        if(n->last().identifier!=alias->name||!same_type(arg->type->element,alias->type))return false;
        const auto* l=decimal_layout(ClassOf(alias->type));
        const auto* e=search_expr(d.body.body->items[0]);
        const auto* method=writer_selected(e);
        if(!l||!method||(l->methods[0]!=method&&l->methods[3]!=method))return false;
        const bool rounds=method==l->methods[3];
        const auto* call=writer_call(e,rounds?1:0,method);
        if(!call||call->callee->kind!=ExprKind::Member||call->callee->facts->entity!=method||
           e->facts->conversion||!IsVoid(e->facts->type))return false;
        const auto& receiver=static_cast<const MemberExpr&>(*call->callee);
        const auto* cv=call->callee->facts->conversion;
        if(receiver.op!=K::OP_DOT||!expected_param_name(receiver.member,method->name)||
           !writer_id(receiver.base,arg->entity,true)||!same_type(receiver.base->facts->type,alias->type)||
           !cv||cv->form!=ConversionForm::Reference||cv->rank!=ConversionRank::Exact||cv->argument||cv->after||
           cv->constructor||cv->temporary||cv->ambiguous||!same_type(cv->target,arg->type))return false;
        if(rounds) {
            const auto* x=call->arguments[0];
            if(!expected_literal(x,"1")||!x->facts||!search_type(x->facts->type,SearchType::Int))return false;
            const auto* to=x->facts->conversion;
            if(!to||to->form!=ConversionForm::Standard||to->first!=LvalueTransform::None||
               to->second!=ValueConversion::IntegralConversion||to->argument||to->constructor||to->after||
               !same_type(to->target,method->type->params[0]))return false;
        }
        if(!decimal_.roots.insert(f).second)return false;
        decimal_.external[f].push_back(method);
        return true;
    }
    // Reconcile pre-deduplication observations with the individually
    // proved direct calls, the per-body demand sets and ODR counters.
    bool decimal_finish() {
        if(!decimal_.primary)return true;
        if(bool(decimal_.aliases[0])!=bool(decimal_.aliases[1])||
           decimal_.formations.size()!=decimal_.keys.size())return false;
        ViewSet methods;
        for(const auto& pair:decimal_.formations) {
            const auto* c=pair.first;
            if(!step(UINT32_MAX)||!decimal_.keys.contains(c)||
               pair.second!=1u+c->templ->dependent_repeats)return false;
            if(!c->complete)continue;
            const auto* layout=decimal_layout(c);
            if(!layout)return false;
            bool active=false;
            const auto* init=c->default_constructor;
            if(init&&(init->definition_demanded||init->used||init->odr_use_observations||init->demand_node)) {
                if(!decimal_.constructors.contains(init)||!methods.insert(init).second)return false;
                active=true;
            }
            for(const auto* f:layout->methods) {
                if(!f||!methods.insert(f).second)return false;
                active|=f->definition_demanded;
            }
            if(!active&&!formatting_.embedded.contains(c))return false;
        }
        for(const auto& item:decimal_.layouts)if(!decimal_.keys.contains(item.first))return false;
        if(methods.empty())return decimal_.external.empty()&&decimal_.local.empty();
        ViewSet approved;
        for(const auto* f:out_.dormant_decimal_methods)if(!step(UINT32_MAX)||!f||!approved.insert(f).second)return false;
        for(const auto& row:decimal_.external)
            if(!step(UINT32_MAX)||(!decimal_.roots.contains(row.first)&&!approved.contains(row.first))||
               methods.contains(row.first)||row.second.empty())return false;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        std::unordered_map<const FunctionEntity*,unsigned> incoming;
        std::unordered_map<const FunctionEntity*,ViewSet> demands;
        for(const auto& use:*uses) {
            const auto* source=use.caller;
            const auto* target=use.target;
            const bool local=methods.contains(source);
            const bool root=decimal_.roots.contains(source);
            if(!target||decimal_.roots.contains(target))return false;
            if(!methods.contains(target)) {
                if(local||root)return false;
                continue;
            }
            if(!use.call||!source)return false;
            auto& expected=local?decimal_.local[source]:decimal_.external[source];
            bool matched=false;
            for(auto& item:expected) {
                if(!step(UINT32_MAX))return false;
                if(item!=target)continue;
                item=expected.back();
                expected.pop_back();
                matched=true;
                break;
            }
            if(!matched)return false;
            ++incoming[target];
            if(local||root)demands[root?nullptr:source].insert(target);
        }
        for(const auto& row:decimal_.external)if(!row.second.empty())return false;
        for(const auto& row:decimal_.local)if(!row.second.empty())return false;
        auto& roots=demands[nullptr];
        for(const auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function)return false;
            if(!methods.contains(n->function))continue;
            if(!n->call||!roots.erase(n->function))return false;
            view_projected_.insert(n->function);
        }
        if(!roots.empty())return false;
        for(const auto* f:methods) {
            if(!step(UINT32_MAX)||f->odr_use_observations!=incoming[f]||
               !view_demand_list(f->demands,demands[f],false))return false;
            if(f->definition_demanded||decimal_.constructors.contains(f))out_.dormant_decimal_methods.push_back(f);
        }
        for(const auto* f:decimal_.roots)out_.dormant_decimal_methods.push_back(f);
        return true;
    }

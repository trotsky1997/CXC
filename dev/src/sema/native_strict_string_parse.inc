// SPDX-License-Identifier: Apache-2.0
// A closed set of dormant numerical string clients. Each parser takes
// the address of an independently checked C ABI declaration. Only the
// formal with that bound address may be called indirectly, once. No
// function, address, inferred runtime contract or exception may escape.
    struct NumberParse {
        const FunctionEntity *pattern=nullptr,*c_str=nullptr,*invalid=nullptr,*range=nullptr,*slot=nullptr;
        const FunctionEntity *roots[8]{},*cases[8]{},*abi[8]{};
        const ClassEntity *same=nullptr,*predicates[8]{};
        const Entity* range_value=nullptr;
        std::vector<Analyzer::NativeFunctionUse> edges;
        bool keys[8]{},traits[8]{},finished=false;
    } parsing_;
    static bool parse_same(const Analyzer::NativeFunctionUse& a,const Analyzer::NativeFunctionUse& b) {
        return a.call==b.call&&a.caller==b.caller&&a.target==b.target&&a.expression==b.expression;
    }
    bool string_parse_observed(const Analyzer::NativeFunctionUse& edge) const {
        for(const auto& known:parsing_.edges)if(parse_same(known,edge))return true;
        return false;
    }
    unsigned string_parse_calls(const FunctionEntity* target) const {
        unsigned n=0;
        for(const auto& edge:parsing_.edges)if(edge.target==target)++n;
        return n;
    }
    bool parse_edge(const FunctionEntity* f,const FunctionEntity* g,const Expr* use,bool call=true) {
        if(!f||!g||g->used||g->deleted||g->is_virtual||g->contracts||g->constructor!=(use==nullptr)||
           !g->odr_use_observations||g->odr_use_observations==UINT8_MAX||parsing_.finished||
           parsing_.edges.size()>=49||(!call&&!use)||(use&&(!use->facts||use->facts->entity!=g||
           bool(use->facts->flags&kDirectCall)!=call)))return false;
        // Constructor observations carry no call expression. The typed
        // throws are checked separately, then reconciled as a multiset.
        const Analyzer::NativeFunctionUse edge{f,g,call,use};
        if(use&&string_parse_observed(edge))return false;
        parsing_.edges.push_back(edge);
        return true;
    }
    static FundamentalType parse_number(unsigned i) {
        using F=FundamentalType;
        const F types[]={F::Int,F::LongInt,F::LongLongInt,F::UnsignedLongInt,F::UnsignedLongLongInt,
                         F::Float,F::Double,F::LongDouble};
        return types[i];
    }
    static bool parse_words(const Slice<DeclSpecifier>& words,unsigned i) {
        using K=TokenKind;
        switch(i) {
        case 0:return access_words(words,{K::KW_INT});
        case 1:return access_words(words,{K::KW_LONG});
        case 2:return access_words(words,{K::KW_LONG,K::KW_LONG});
        case 3:return access_words(words,{K::KW_UNSIGNED,K::KW_LONG});
        case 4:return access_words(words,{K::KW_UNSIGNED,K::KW_LONG,K::KW_LONG});
        case 5:return access_words(words,{K::KW_FLOAT});
        case 6:return access_words(words,{K::KW_DOUBLE});
        case 7:return access_words(words,{K::KW_LONG,K::KW_DOUBLE});
        }
        return false;
    }
    bool parse_symbol(const FunctionEntity* f,std::string_view symbol,unsigned arity) {
        // C symbol identity is part of the ABI. A function of the same
        // type, a definition, an alias or a second overload is not that
        // external interface.
        if(!f||!f->name||std::string_view(f->name->spelling,f->name->length)!=symbol||
           !f->c_linkage||f->member||f->is_static||f->is_inline||f->owner!=graph_.global||
           f->internal_linkage||f->is_operator||f->implicit||f->primary||f->templated||f->instantiated||
           f->is_virtual||f->defined||f->definition_demanded||f->used||f->noreturn||!f->nothrow||
           f->deleted||f->defaulted||f->noexcept_pending||f->overloadable||f->unavailable||f->contracts||
           f->body||f->demands||f->last_demand||f->scope||f->default_arguments||f->constraint_predicate||
           f->is_constexpr||f->is_consteval||f->naked||f->denotes||f->allocation!=AllocationRole::None||
           f->builtin!=BuiltinFunction::None||graph_.symbol_attributes(f)||graph_.asm_label(f)||
           graph_.object_alias_index.find(f)!=PointerMap::kMissing||!explicit_abi_supported(f)||
           !checked_type(f->type)||f->type->kind!=TypeKind::Function||f->type->variadic||
           f->type->function_cv||f->type->param_count!=arity||!checked_type(f->type->element))return false;
        const auto* slot=graph_.names.find(graph_.global,f->name);
        const auto* node=slot?slot->functions:nullptr;
        const auto* b=node?node->binding:nullptr;
        return b&&!node->next&&b->entity==f&&b->name==f->name&&!b->introduced_by_using&&!b->invisible&&!b->hidden&&
            b->declared_in==graph_.global&&binding_identity(b);
    }
    bool parse_provider(const FunctionEntity* f,const Expr* expression,unsigned i) {
        const char* symbols[]={"strtol","strtol","strtoll","strtoul","strtoull","strtof","strtod","strtold"};
        const auto* g=writer_selected(expression);
        const bool integral=i<5;
        if(!parse_symbol(g,symbols[i],integral?3:2)||!writer_id(expression,g,true)||expression->facts->flags||
           !same_type(expression->facts->type,g->type)||!writer_scalar(expression,LvalueTransform::FunctionToPointer)||
           !float_fundamental(g->type->element,parse_number(i?i:1))||!g->type->params||
           !search_type(g->type->params[0],SearchType::Read)||!search_type(g->type->params[1],SearchType::Table)||
           (integral&&!float_fundamental(g->type->params[2],FundamentalType::Int)))return false;
        const auto* ptr=expression->facts->conversion->result;
        const auto* slot=graph_.names.find(f->owner,g->name);
        const auto* fn=slot?slot->functions:nullptr;
        const auto* b=fn?fn->binding:nullptr;
        if(!b||fn->next||b->entity!=g||b->name!=g->name||b->declared_in!=f->owner||
           !b->introduced_by_using||b->invisible||b->hidden||!binding_identity(b)||
           !checked_type(ptr)||ptr->kind!=TypeKind::Pointer||ptr->cv||!same_type(ptr->element,g->type)||
           !parse_edge(f,g,expression,false))return false;
        parsing_.abi[i]=g;
        return true;
    }
    bool parse_function(const FunctionEntity* f) {
        if(!f||!f->name||f->member||f->is_constexpr||f->is_consteval||f->nothrow||f->noexcept_pending||
           f->c_linkage||f->internal_linkage||f->is_operator||f->implicit||f->explicit_object||
           f->is_static||f->is_virtual||f->used||f->defaulted||f->deleted||f->always_inline||f->gnu_inline||
           f->naked||f->noreturn||f->unavailable||f->overloadable||f->explicit_instantiation||
           f->explicit_specialization||f->extern_instantiation||f->contracts||f->constraint_predicate||
           f->unanalyzed_body||!f->defined||!f->scope||f->scope->kind!=ScopeKind::Function||
           f->scope->entity!=f||f->scope->directives||!f->body||!f->body->body||f->body->ctor_initializer||
           f->body->try_block||f->body->reserved_call||!f->parameters||f->parameters->ellipsis||
           graph_.symbol_attributes(f)||graph_.asm_label(f)||f->denotes||!explicit_abi_supported(f)||
           !checked_type(f->type)||f->type->kind!=TypeKind::Function||!f->type->params||f->type->variadic||
           f->type->function_cv||!checked_type(f->type->element))return false;
        return true;
    }
    bool parse_header(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner,unsigned count) {
        if(!parse_function(f)||d.attributes||!d.declared||d.declared->entity!=f||d.declared->name!=f->name||
           f->owner!=owner||f->definition_location!=d.location+1||f->body->body!=d.body.body||
           f->odr_use_observations||f->definition_demanded||f->demands||f->last_demand||f->demand_node||
           f->primary||f->instantiated||f->parameters->parameters.size!=count||f->type->param_count!=count||
           !probe_name(d.declarator,d.declared,owner,true)||!isolated_at(owner,f->definition_ordinal))return false;
        const auto& suffix=d.declarator->suffixes[0];
        const auto* slot=graph_.names.find(owner,f->name);
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||
           RequiresClause(&suffix)||!suffix.qualifiers.empty()||!slot||!slot->functions||
           slot->functions->next||slot->functions->binding!=d.declared)return false;
        auto* b=f->scope->bindings;
        for(unsigned i=0;i<count;++i) {
            const auto* p=f->parameters->parameters[i];
            if(!p||p->explicit_object||!p->declarator||!b||!b->name||!checked_type(f->type->params[i])||
               !expected_param_name(p->declarator->name,b->name)||
               !exchange_parameter(f->scope,b,b->name,f->type->params[i]))return false;
            b=b->next;
        }
        return !b;
    }
    bool parse_string(const ParameterDeclaration& p,const Type* t,const Scope* lexical,bool primary) {
        using K=TokenKind;
        const auto& w=p.specifiers;
        return w.size==2&&search_word(w[0],K::KW_CONST)&&w[1].kind==DeclSpecKind::Name&&
            string_fp_alias(lexical,w[1].name,string_fp_.alias,primary?1:0)&&
            cast_reference_declarator(p.declarator,K::OP_AMP,false,false)&&t->kind==TypeKind::LValueReference&&
            checked_type(t->element)&&t->element->cv==kConst&&same_type(t->element->unqualified,string_fp_.alias->type);
    }
    bool parse_position(const ParameterDeclaration& p,const Type* t,const Scope* lexical,bool primary) {
        using K=TokenKind;
        if(p.specifiers.size!=1||!cast_reference_declarator(p.declarator,K::OP_STAR,false,false)||
           t->kind!=TypeKind::Pointer||t->cv||!same_type(t->element,decimal_.size))return false;
        if(primary)return unit_size_name(p.specifiers[0],lexical,t->element);
        const auto* n=p.specifiers[0].kind==DeclSpecKind::Name?p.specifiers[0].name:nullptr;
        if(!plain_name(n)||n->qualified())return false;
        const auto* slot=graph_.names.find(lexical,n->last().identifier);
        const auto* b=slot?slot->type:nullptr;
        return b&&b->kind==BindingKind::TypeAlias&&b->introduced_by_using&&binding_identity(b)&&same_type(b->type,t->element);
    }
    bool string_parse_template(const TemplateDecl& d,const Scope* owner) {
        using K=TokenKind;
        if(!string_fp_.alias||parsing_.pattern||!strings_.definition||!tag_mode(owner)||grouped_observation_||
           owner->parent!=strings_.owner->owner||!d.parameters||d.parameters->parameters.size!=3||
           TemplateConstraint(d)||!d.declaration||d.declaration->kind!=DeclKind::Function)return false;
        const auto& def=static_cast<const FunctionDecl&>(*d.declaration);
        const auto* f=def.declared?function(def.declared):nullptr;
        if(!parse_header(def,f,owner,5)||f->default_arguments||f->parameters->has_defaults||
           !f->templated||f->is_inline||f->inline_member||!f->template_parameters||
           f->scope->parent!=f->template_parameters||f->template_parameters->parent!=owner||
           f->body->body->items.size!=13)return false;
        const auto* h=HeadOf(f);
        const ConstraintPredicate* g=nullptr;
        if(!h||!h->parameters||h->count!=3||h->trailing_pack!=2||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,g)||g)return false;
        const auto* scope=f->template_parameters;
        for(unsigned i=0;i<2;++i) {
            if(!selector_type_head(d.parameters->parameters[i],h->parameters[i],scope,i,false,
                 h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr)||
               h->parameters[i]->owner!=scope)return false;
        }
        const auto* w=d.parameters->parameters[2];
        const auto* pack=h->parameters[2];
        if(!w||w->kind!=TemplateParameterKind::Type||!w->pack||!w->name||w->default_type||w->default_value||
           !pack||!pack->pack||pack->non_type||pack->template_template||pack->owner!=scope||pack->index!=2||
           pack->name!=w->name||!pack->canonical||!checked_type(pack->type)||pack->type->kind!=TypeKind::TemplateParameter||
           (h->defaults&&h->defaults[2])||(h->default_values&&h->default_values[2]))return false;
        const auto* entry=graph_.names.find(scope,w->name);
        const auto& a=f->parameters->parameters;
        const auto* p=a[4]->declarator;
        const auto* t=f->type;
        if(!entry||!entry->type||entry->type->entity!=pack||!same_type(entry->type->type,pack->type)||
           def.specifiers.size!=1||!view_named(def.specifiers[0],h->parameters[0]->name)||
           !same_type(t->element,h->parameters[0]->type)||!access_words(a[0]->specifiers,{K::KW_CONST,K::KW_CHAR})||
           !cast_reference_declarator(a[0]->declarator,K::OP_STAR,false,false)||!search_type(t->params[0],SearchType::Read)||
           !parse_string(*a[1],t->params[1],scope,true)||!parse_position(*a[2],t->params[2],scope,true)||
           a[3]->specifiers.size!=1||!view_named(a[3]->specifiers[0],h->parameters[1]->name)||
           !same_type(t->params[3],h->parameters[1]->type)||!search_scalar_declarator(a[3]->declarator)||
           a[4]->specifiers.size!=1||!view_named(a[4]->specifiers[0],pack->name)||
           t->params[4]->kind!=TypeKind::Expansion||!same_type(t->params[4]->element,pack->type)||
           p->pack!=PackPosition::BeforeName||p->abstract||p->attributes||p->nested||!p->pointers.empty()||
           !p->suffixes.empty()||p->c_prototype_star||p->c_nested_type_attributes)return false;
        for(const auto* formal:a)if(formal->default_argument)return false;
        parsing_.pattern=f;
        return true;
    }
    bool parse_null(const Expr* e,const Type* t) {
        if(!emit_keyword(e,TokenKind::KW_NULLPTR)||!e->facts||!pair_standard(e->facts->conversion)||
           e->facts->entity||e->facts->flags||!search_type(e->facts->type,SearchType::Null))return false;
        const auto* c=e->facts->conversion;
        return c->first==LvalueTransform::None&&c->second==ValueConversion::NullPointer&&same_type(c->target,t);
    }
    bool parse_defaults(const FunctionEntity* f,bool integral) {
        const auto& a=f->parameters->parameters;
        if(!f->default_arguments||!f->parameters->has_defaults||f->default_arguments[0]||a[0]->default_argument||
           !parse_string(*a[0],f->type->params[0],f->owner,false)||
           !parse_position(*a[1],f->type->params[1],f->owner,false))return false;
        if(integral&&(!parse_words(a[2]->specifiers,0)||!search_scalar_declarator(a[2]->declarator)||
                      !float_fundamental(f->type->params[2],FundamentalType::Int)))return false;
        for(unsigned j=1;j<a.size;++j) {
            const auto* init=a[j]->default_argument;
            const auto* e=f->default_arguments[j];
            if(!e||!init||init->kind!=InitializerKind::Assign||init->expression!=e||init->array_copy||
               !init->arguments.empty()||(j==1?!parse_null(e,f->type->params[1]):
               !access_const(e,"10",FundamentalType::Int)||!writer_scalar(e)))return false;
        }
        return true;
    }
    bool string_parse_root(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        using K=TokenKind;
        if(!parsing_.pattern||!f||owner!=string_fp_.alias->declared_in||!f->type||
           f->type->kind!=TypeKind::Function||!f->type->element)return false;
        unsigned i=0;
        while(i<8&&!float_fundamental(f->type->element,parse_number(i)))++i;
        const bool integral=i<5;
        if(i>=8||parsing_.roots[i]||!parse_header(d,f,owner,integral?3:2)||!f->is_inline||
           f->inline_member||f->templated||f->scope->parent!=owner||f->body->body->items.size!=1||
           !binding_identity(d.declared)||d.specifiers.size<2||!search_word(d.specifiers[0],K::KW_INLINE)||
           !parse_words({d.specifiers.data+1,d.specifiers.size-1},i)||!parse_defaults(f,integral))return false;
        const auto* e=inert_return(f->body->body->items[0]);
        const auto* g=writer_selected(e);
        const auto* call=writer_call(e,integral?5:4,g);
        if(!g||g->primary!=parsing_.pattern||!checked_type(g->type)||!same_type(g->type->element,f->type->element)||
           !call||call->callee->kind!=ExprKind::Id||call->callee->facts->entity!=g||
           call->callee->facts->flags||call->callee->facts->conversion||call->callee->adl_only||
           !same_type(call->callee->facts->type,g->type)||!same_type(call->facts->type,f->type->element)||
           call->facts->flags!=kDirectCall||!writer_scalar(call))return false;
        const auto* n=static_cast<const IdExpr*>(call->callee)->name;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=4||
           !invoke_component(n->last(),1)||n->last().identifier!=g->name||
           !element_namespace(f->scope,n,g->owner,3))return false;
        const auto& arg=n->last().arguments[0];
        const auto& a=call->arguments;
        const auto* input=f->scope->bindings;
        std::string label;
        if(arg.pack||!arg.type||arg.expression||!selector_empty_declarator(arg.type->declarator)||
           !parse_words(arg.type->specifiers,i)||!writer_literal(a[0],label,true)||
           label!=std::string_view(f->name->spelling,f->name->length)||
           !writer_scalar(a[0],LvalueTransform::ArrayToPointer)||
           !writer_id(a[1],input->entity,true)||!render_value(a[1])||!a[1]->facts->conversion||
           !same_type(a[1]->facts->conversion->target,input->type)||!same_type(a[1]->facts->type,input->type->element)||
           !access_id(a[2],input->next->entity)||!parse_provider(f,a[3],i)||
           (integral&&!access_id(a[4],input->next->next->entity))||!parse_edge(f,g,call)||
           !parse_instance(g,i))return false;
        parsing_.roots[i]=f;
        parsing_.cases[i]=g;
        return true;
    }
    bool string_parse_key(const SpecializationKey& key,const Entity* e) {
        if(!parsing_.pattern)return true;
        if(key.primary==parsing_.pattern) {
            if(!e||key.count!=3||!key.arguments)return false;
            for(unsigned i=0;i<8;++i) {
                const auto* f=parsing_.cases[i];
                if(f!=e)continue;
                if(parsing_.keys[i]||key.arguments!=ArgumentsOf(f)||f->primary!=key.primary||
                   !same_type(key.arguments[0],f->type->element)||!same_type(key.arguments[1],f->type->params[3]))
                    return false;
                const auto* pack=key.arguments[2];
                if(!checked_type(pack)||pack->kind!=TypeKind::Pack||pack->param_count!=unsigned(i<5)||
                   (i<5&&(!pack->params||!same_type(pack->params[0],f->type->params[4]))))return false;
                parsing_.keys[i]=true;
                return true;
            }
            return false;
        }
        if(parsing_.same&&key.primary==parsing_.same)for(unsigned i=0;i<8;++i) {
            const auto* c=parsing_.predicates[i];
            if(!c||c!=e)continue;
            if(parsing_.traits[i]||key.count!=2||!key.arguments||!c->templ||
               c->templ->arguments!=key.arguments||!float_fundamental(key.arguments[0],parse_number(i))||
               !float_fundamental(key.arguments[1],FundamentalType::Int))return false;
            parsing_.traits[i]=true;
            break;
        }
        return true;
    }
    struct ParseFrame {
        const FunctionEntity* fn;
        const Entity *param[5]{};
        FPLocal start{},end{},slot{},saved{},value{},error{};
    };
    bool parse_inputs(ParseFrame& a) {
        using K=TokenKind;
        const auto* f=a.fn;
        const auto& s=f->body->body->items;
        if(!string_fp_local(a.start,s[0],f,0,true)||!string_fp_local(a.end,s[1],f,0,true)||
           !string_fp_local(a.slot,s[2],f,0,true)||!string_fp_local(a.saved,s[3],f,0)||
           !string_fp_local(a.value,s[5],f,0)||!string_fp_local(a.error,s[6],f,0)||
           !access_words(a.start.decl->specifiers,{K::KW_CONST,K::KW_CHAR})||
           !access_words(a.end.decl->specifiers,{K::KW_CHAR})||!access_words(a.slot.decl->specifiers,{K::KW_INT})||
           !access_words(a.value.decl->specifiers,{K::KW_CONST,K::KW_AUTO})||
           !search_type(a.start.var->type,SearchType::Read)||!search_type(a.end.var->type,SearchType::Mutable)||
           !parse_null(a.end.value,a.end.var->type)||a.slot.var->type->kind!=TypeKind::Pointer||
           a.slot.var->type->cv||!float_fundamental(a.slot.var->type->element,FundamentalType::Int))return false;
        for(const auto* v:{a.end.var,a.slot.var,a.saved.var,a.value.var,a.error.var})
            if(v->owner!=a.start.var->owner)return false;
        const auto* c=writer_selected(a.start.value);
        const auto* read=writer_call(a.start.value,0,c);
        if(!c||!c->name||!c->member||c->is_static||!c->nothrow||(parsing_.c_str&&parsing_.c_str!=c)||
           !read||read->facts->flags!=(kDirectCall|kDependentUse|kValueDependentUse)||!writer_scalar(read)||
           !same_type(read->facts->type,a.start.var->type)||read->callee->kind!=ExprKind::Member||
           read->callee->facts->flags!=(kBoundMember|kDependentUse|kValueDependentUse)||
           read->callee->facts->entity!=c||!same_type(read->callee->facts->type,c->type))return false;
        const auto& m=static_cast<const MemberExpr&>(*read->callee);
        const auto* ref=m.facts->conversion;
        if(m.op!=K::OP_DOT||!expected_param_name(m.member,c->name)||!writer_id(m.base,a.param[1],true)||
           !render_value(m.base)||m.base->facts->conversion||!same_type(m.base->facts->type,a.param[1]->type->element)||
           !ref||ref->form!=ConversionForm::Reference||!ref->implicit_object||ref->temporary||ref->ambiguous||
           ref->argument||ref->constructor||ref->after||!same_type(ref->target,a.param[1]->type)||
           !parse_edge(f,c,read))return false;
        const auto* g=writer_selected(a.slot.value);
        const auto* slot=writer_call(a.slot.value,0,g);
        if(!parse_symbol(g,"cx_errno_location",0)||(parsing_.slot&&parsing_.slot!=g)||
           !slot||slot->facts->flags!=kDirectCall||!writer_scalar(slot)||!writer_id(slot->callee,g,true)||
           slot->callee->facts->conversion||slot->callee->facts->flags||!same_type(slot->callee->facts->type,g->type)||
           !same_type(slot->facts->type,a.slot.var->type)||!same_type(slot->facts->type,g->type->element)||
           !parse_edge(f,g,slot))return false;
        parsing_.slot=g;
        parsing_.c_str=c;
        return true;
    }
    bool parse_errno(const ParseFrame& a) {
        using K=TokenKind;using F=FundamentalType;
        const auto& s=a.fn->body->body->items;
        for(const auto* v:{&a.saved,&a.error}) {
            const auto* src=writer_unary(v->value,K::OP_STAR);
            if(!access_words(v->decl->specifiers,{K::KW_CONST,K::KW_INT})||v->var->type->cv!=kConst||
               !float_fundamental(v->var->type->unqualified,F::Int)||!src||!access_op(src,F::Int)||
               !writer_scalar(src,LvalueTransform::LvalueToRvalue)||!access_id(src->operand,a.slot.var))return false;
        }
        const auto* test=emit_branch(s[7]);
        const auto* ok=test?writer_unary(test->condition.expression,K::OP_LNOT):nullptr;
        if(!ok||!access_op(ok,F::Bool)||!writer_scalar(ok)||!access_id(ok->operand,a.error.var,ValueConversion::Boolean))
            return false;
        for(unsigned j=0;j<2;++j) {
            const auto* assign=expected_binary(search_expr(j?test->then_branch:s[4]),K::OP_ASS,ExprKind::Assign);
            const auto* dst=assign?writer_unary(assign->left,K::OP_STAR):nullptr;
            if(!dst||!access_op(dst,F::Int)||dst->facts->conversion||!access_id(dst->operand,a.slot.var)||
               assign->alternative||!access_op(assign,F::Int)||assign->facts->conversion||
               !writer_scalar(assign->right,j?LvalueTransform::LvalueToRvalue:LvalueTransform::None)||
               (j?!access_id(assign->right,a.saved.var):!access_const(assign->right,"0",F::Int)))return false;
        }
        return true;
    }
    bool parse_indirect(const ParseFrame& a,const FunctionEntity* provider) {
        const auto* t=provider->type;
        const auto* e=a.value.value;
        if(!e||e->kind!=ExprKind::Call||!render_value(e)||e->facts->entity||!writer_scalar(e)||
           e->facts->flags!=(kImplicit|kDependentUse|kValueDependentUse)||e->facts->category!=ValueCategory::PRValue||
           !same_type(e->facts->type,t->element)||a.value.var->type->cv!=kConst||
           !same_type(a.value.var->type->unqualified,t->element))return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto& args=call.arguments;
        if(!access_id(call.callee,a.param[3])||args.size!=t->param_count||
           !access_id(args[0],a.start.var)||!same_type(a.start.var->type,t->params[0])||
           (args.size==3&&!access_id(args[2],a.param[4])))return false;
        const auto* address=writer_unary(args[1],TokenKind::OP_AMP);
        if(!address||!render_value(address)||!writer_scalar(address)||!same_type(address->facts->type,t->params[1])||
           !writer_id(address->operand,a.end.var,true)||!render_value(address->operand)||
           address->operand->facts->conversion||!same_type(address->operand->facts->type,a.end.var->type))return false;
        // Even the floating cases (an empty pack) originate in this
        // exact expansion. Reject substitutions by a different pack.
        const auto* raw=iterator_declaration(parsing_.pattern->body->body->items[5],DeclKind::Simple);
        if(!raw)return false;
        const auto& vars=static_cast<const SimpleDecl&>(*raw).declarators;
        const auto* x=vars.size==1?vars[0].initializer:nullptr;
        const auto* origin=x?writer_call(x->expression,3,nullptr):nullptr;
        const auto* pack=origin?origin->arguments[2]:nullptr;
        if(!pack||pack->kind!=ExprKind::PackExpansion||pack->facts||pack->adl_only)return false;
        const auto* id=static_cast<const PackExpansionExpr&>(*pack).pattern;
        const auto* formal=parsing_.pattern->parameters->parameters[4]->declarator->name;
        return id&&id->kind==ExprKind::Id&&!id->facts&&!id->adl_only&&unqualified_id(id,formal->last().identifier);
    }
    bool parse_instance(const FunctionEntity* f,unsigned i) {
        const auto* p=parsing_.pattern;
        const auto* g=parsing_.abi[i];
        if(!g||!parse_function(f)||f->owner!=p->owner||f->name!=p->name||f->primary!=p||
           f->definition_location!=p->definition_location||f->parameters!=p->parameters||f->body->body==p->body->body||
           f->templated||!f->instantiated||f->instantiation!=FactState::Done||!f->definition_demanded||
           f->odr_use_observations!=1||!f->demand_node||HeadOf(f)||f->template_parameters||PatternOf(f)||
           !ArgumentsOf(f)||f->default_arguments||f->is_inline||!f->inline_member||f->type->param_count!=(4u+unsigned(i<5))||
           !float_fundamental(f->type->element,parse_number(i)))return false;
        ParseFrame a{f};
        auto* formal=p->scope->bindings;
        auto* v=f->scope->bindings;
        for(unsigned j=0;j<f->type->param_count;++j) {
            const auto* t=f->type->params[j];
            if(!v||!v->name||!checked_type(t)||!exchange_parameter(f->scope,v,v->name,t)||
               (j!=4&&v->name!=formal->name)||(j<3&&!same_type(t,p->type->params[j]))||
               (j==3&&(t->kind!=TypeKind::Pointer||t->cv||!same_type(t->element,g->type)))||
               (j==4&&!same_type(t,g->type->params[2])))return false;
            a.param[j]=v->entity;
            formal=formal->next;v=v->next;
        }
        const auto& s=f->body->body->items;
        if(v||s.size!=13)return false;
        for(unsigned n=0;n<13;++n) {
            const auto* raw=p->body->body->items[n];
            if(!s[n]||!raw||raw==s[n]||raw->selection_init||s[n]->selection_init||
               raw->kind!=s[n]->kind||raw->location!=s[n]->location)return false;
        }
        if(!parse_inputs(a)||!parse_errno(a)||!parse_indirect(a,g)||!parse_failure(a)||!parse_narrow(a,i)||!parse_result(a,i))return false;
        return true;
    }
    bool parse_throw(const ParseFrame& a,const Stmt* s,bool range) {
        if(!s||s->kind!=StmtKind::Throw||s->selection_init)return false;
        const auto* e=static_cast<const ValueStmt*>(s)->value;
        const auto* g=writer_selected(e);
        if(!g||e->kind!=ExprKind::FunctionalCast||!render_value(e)||!writer_scalar(e)||
           e->facts->flags!=(kDependentUse|kValueDependentUse)||e->facts->category!=ValueCategory::PRValue||
           e->facts->type->cv||!g->member||!g->constructor||g->is_static||g->body||g->defined||g->is_inline||
           g->is_constexpr||g->is_consteval||g->default_arguments||g->nothrow||g->noexcept_pending||
           !checked_type(g->type)||g->type->kind!=TypeKind::Function||g->type->param_count!=1||!g->type->params||
           g->type->variadic||!search_type(g->type->params[0],SearchType::Read))return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
        const auto* cls=ClassOf(e->facts->type);
        if(!cls||cls->scope!=g->owner||cls->owner!=string_fp_.alias->declared_in||
           cast.compound_type||cast.compound_storage||cast.braced||cast.aggregate||cast.arguments.size!=1||
           cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name||!access_id(cast.arguments[0],a.param[0]))return false;
        const auto* n=cast.type[0].name;
        auto& chosen=range?parsing_.range:parsing_.invalid;
        if(!element_namespace(a.fn->scope,n,cls->owner,1)||!invoke_component(n->last(),0)||
           n->last().identifier!=cls->name||(chosen&&chosen!=g)||(range&&parsing_.invalid==g)||
           !parse_edge(a.fn,g,nullptr))return false;
        chosen=g;
        return true;
    }
    bool parse_failure(const ParseFrame& a) {
        using K=TokenKind;
        const auto& s=a.fn->body->body->items;
        const auto* empty=emit_branch(s[8]);
        const auto* limit=emit_branch(s[9]);
        const auto* x=empty?expected_binary(empty->condition.expression,K::OP_EQ):nullptr;
        const auto* y=limit?expected_binary(limit->condition.expression,K::OP_EQ):nullptr;
        if(!x||!y||x->alternative||y->alternative||!writer_scalar(x)||!writer_scalar(y)||
           !access_op(x,FundamentalType::Bool)||!access_op(y,FundamentalType::Bool)||
           !writer_id(x->left,a.end.var,true)||!render_value(x->left)||!same_type(x->left->facts->type,a.end.var->type)||
           !x->left->facts->conversion||!x->left->facts->conversion->qualification||
           x->left->facts->conversion->form!=ConversionForm::Standard||
           x->left->facts->conversion->first!=LvalueTransform::LvalueToRvalue||
           x->left->facts->conversion->second!=ValueConversion::None||
           !same_type(x->left->facts->conversion->target,a.start.var->type)||
           !access_id(x->right,a.start.var)||!access_id(y->left,a.error.var)||
           !parse_throw(a,empty->then_branch,false)||!parse_throw(a,limit->then_branch,true))return false;
        const auto* e=y->right;
        if(!e||e->kind!=ExprKind::Id||!e->facts||e->facts->flags!=kFolded||!e->facts->entity||
           e->facts->entity->kind!=EntityKind::Enumerator||e->facts->category!=ValueCategory::PRValue||
           !pair_standard(e->facts->conversion)||e->facts->conversion->first!=LvalueTransform::None||
           e->facts->conversion->second!=ValueConversion::FixedEnumPromotion||
           !same_type(e->facts->conversion->target,a.slot.var->type->element))return false;
        const auto* v=static_cast<const EnumeratorEntity*>(e->facts->entity);
        if(!v->enumeration||v->enumeration->owner!=graph_.global||!inert_int_enums_.contains(v->enumeration)||v->extended_value||v->value_dependent||
           !v->name||!unqualified_id(e,v->name)||v->value.bits!=34||e->facts->value!=34||
           !same_type(v->type,e->facts->type)||(parsing_.range_value&&parsing_.range_value!=v))return false;
        parsing_.range_value=v;
        return true;
    }
    bool parse_predicate(const ParseFrame& a,const Expr* e,unsigned i) {
        const bool equal=i==0;
        if(!e||e->kind!=ExprKind::Id||!render_value(e)||!writer_scalar(e,LvalueTransform::LvalueToRvalue)||
           e->facts->flags!=(kDependentUse|kValueDependentUse|kStaticConstant)||!e->facts->entity||
           e->facts->category!=ValueCategory::LValue||e->facts->entity->kind!=EntityKind::Variable)return false;
        const auto* n=static_cast<const IdExpr&>(*e).name;
        if(!n||n->global||!n->dependent_qualifier||n->typename_keyword||n->components.size!=2||
           !invoke_component(n->components[0],2)||!invoke_component(n->last(),0))return false;
        const auto& part=n->components[0];
        const auto* ns=parsing_.pattern->owner->parent;
        const auto* slot=graph_.names.find(ns,part.identifier);
        const auto* tag=slot?slot->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||!tag->entity||tag->entity->kind!=EntityKind::Class||
           !selector_written_type_arg(part.arguments[0],HeadOf(parsing_.pattern)->parameters[0]->name)||
           part.arguments[1].pack||part.arguments[1].expression||!part.arguments[1].type||
           !selector_empty_declarator(part.arguments[1].type->declarator)||
           !parse_words(part.arguments[1].type->specifiers,0))return false;
        const auto* trait=static_cast<const ClassEntity*>(tag->entity);
        if(!invoke_tag(trait,ns,part)||!same_type_patterns_.contains(trait)||
           !same_type_patterns_.at(trait).partial||(parsing_.same&&parsing_.same!=trait)||
           n->last().identifier!=predicate_value_name(trait))return false;
        const auto* cls=analyzer_.existing_binary_class_specialization(trait,a.fn->type->element,a.slot.var->type->element);
        const auto* form=cls?cls->templ:nullptr;
        if(!form||form->role!=TemplateRole::Specialization||form->pattern!=trait||form->dependent||
           form->argument_count!=2||!form->arguments||form->explicit_specialization||form->explicit_instantiation||
           form->extern_instantiation||form->alias_stand_in||!cls->complete||!cls->scope||!cls->empty||
           cls->members||cls->member_count||cls->dynamic||cls->polymorphic||
           form->partial!=(equal?same_type_patterns_.at(trait).partial:nullptr))return false;
        const auto* base=same_type_base(cls,equal);
        if(!checked_inherited_predicate_value(cls,base,equal)||e->facts->entity->owner!=base->scope||
           e->facts->entity->name!=n->last().identifier||!same_type(e->facts->type,e->facts->entity->type))return false;
        const auto* lookup=graph_.names.find(base->scope,n->last().identifier);
        if(!lookup||!lookup->value||lookup->value->entity!=e->facts->entity)return false;
        parsing_.same=trait;
        parsing_.predicates[i]=cls;
        ++out_.same_type_concrete_checks;
        ++out_.same_type_value_checks;
        return true;
    }
    bool parse_int_limit(const Expr* e) {
        if(!e||e->kind!=ExprKind::Literal||!access_op(e,FundamentalType::Int)||
           e->facts->value!=2147483647u||e->facts->category!=ValueCategory::PRValue)return false;
        const auto& literal=static_cast<const LiteralExpr&>(*e);
        return !literal.floating&&!literal.imaginary&&!literal.bit_int&&!literal.has_string_value;
    }
    bool parse_narrow(const ParseFrame& a,unsigned i) {
        using K=TokenKind;using F=FundamentalType;
        const auto* s=a.fn->body->body->items[10];
        if(!s||s->kind!=StmtKind::If)return false;
        const auto& test=static_cast<const IfStmt&>(*s);
        if(!test.is_constexpr||test.condition.declaration||test.else_branch||test.consteval_kind!=IfStmt::Consteval::None||
           test.constexpr_value!=1+unsigned(i==0)||!parse_predicate(a,test.condition.expression,i))return false;
        const auto* block=expansion_block(test.then_branch,1);
        const auto* check=block?emit_branch((*block)[0]):nullptr;
        const auto* either=check?expected_binary(check->condition.expression,K::OP_LOR):nullptr;
        const auto* low=either?expected_binary(either->left,K::OP_LT):nullptr;
        const auto* high=either?expected_binary(either->right,K::OP_GT):nullptr;
        if(!either||!low||!high||either->alternative||low->alternative||high->alternative)return false;
        // The non-int branch is discarded. Compare to the same source
        // statement whose entire typed body is required in the int case.
        if(i) {
            const auto* first=parsing_.pattern->body->body->items[10];
            const auto* origin=expansion_block(static_cast<const IfStmt&>(*first).then_branch,1);
            const auto* other=origin?emit_branch((*origin)[0]):nullptr;
            return other&&other->location==check->location&&other->then_branch->location==check->then_branch->location&&
                   check->then_branch->kind==StmtKind::Throw&&!either->facts&&!low->facts&&!high->facts;
        }
        for(const auto* branch:{either,low,high})
            if(!render_value(branch)||branch->facts->entity||!writer_scalar(branch)||
               !float_fundamental(branch->facts->type,F::Bool))return false;
        const auto* delta=expected_binary(low->right,K::OP_MINUS);
        const auto* minus=delta?writer_unary(delta->left,K::OP_MINUS):nullptr;
        if(!minus||delta->alternative||!access_op(delta,F::LongInt)||!access_op(minus,F::Int)||
           !access_const(delta->right,"1L",F::LongInt)||!parse_int_limit(minus->operand)||!parse_int_limit(high->right)||
           !access_id(low->left,a.value.var)||!access_id(high->left,a.value.var)||
           !parse_throw(a,check->then_branch,true))return false;
        return true;
    }
    bool parse_result(const ParseFrame& a,unsigned i) {
        using K=TokenKind;
        const auto& s=a.fn->body->body->items;
        const auto* test=emit_branch(s[11]);
        const auto* gate=test?test->condition.expression:nullptr;
        if(!writer_id(gate,a.param[2],true)||!same_type(gate->facts->type,a.param[2]->type)||
           !pair_standard(gate->facts->conversion)||gate->facts->conversion->first!=LvalueTransform::LvalueToRvalue||
           gate->facts->conversion->second!=ValueConversion::PointerBoolean)return false;
        const auto* set=expected_binary(search_expr(test->then_branch),K::OP_ASS,ExprKind::Assign);
        const auto* dst=set?writer_unary(set->left,K::OP_STAR,false,kDependentUse|kValueDependentUse):nullptr;
        if(!dst||set->alternative||!render_value(set)||set->facts->entity||set->facts->conversion||
           !same_type(set->facts->type,decimal_.size)||!render_value(dst)||dst->facts->conversion||
           !same_type(dst->facts->type,decimal_.size)||!access_id(dst->operand,a.param[2])||
           !set->right||set->right->kind!=ExprKind::Cast||!render_value(set->right)||!writer_scalar(set->right)||
           !same_type(set->right->facts->type,decimal_.size))return false;
        const auto& count=static_cast<const CastExpr&>(*set->right);
        const auto* distance=expected_binary(count.operand,K::OP_MINUS);
        if(count.cast!=K::KW_STATIC_CAST||!count.type||!selector_empty_declarator(count.type->declarator)||
           count.type->specifiers.size!=1||!unit_size_name(count.type->specifiers[0],a.fn->scope,decimal_.size)||
           !distance||distance->alternative||!access_op(distance,FundamentalType::LongInt)||
           !access_id(distance->left,a.end.var)||!access_id(distance->right,a.start.var))return false;
        const auto* e=inert_return(s[12]);
        if(!e||e->kind!=ExprKind::Cast||!render_value(e)||!writer_scalar(e)||e->facts->entity||
           !same_type(e->facts->type,a.fn->type->element))return false;
        const auto& result=static_cast<const CastExpr&>(*e);
        const auto* h=HeadOf(parsing_.pattern);
        return result.cast==K::KW_STATIC_CAST&&result.type&&selector_empty_declarator(result.type->declarator)&&
               result.type->specifiers.size==1&&view_named(result.type->specifiers[0],h->parameters[0]->name)&&
               access_id(result.operand,a.value.var,i?ValueConversion::None:ValueConversion::IntegralConversion);
    }
    bool string_parse_audit() {
        const auto* uses=analyzer_.native_function_uses();
        const auto* pattern=parsing_.pattern;
        if(!pattern||!uses||uses->size()>budget_||parsing_.finished||parsing_.edges.size()!=49||
           !parsing_.slot||!parsing_.c_str||!parsing_.invalid||!parsing_.range||
           !parsing_.range_value||!parsing_.same)return false;
        budget_-=uses->size();
        ViewSet roots,instances,providers,expected;
        for(unsigned i=0;i<8;++i) {
            const auto* f=parsing_.cases[i];
            const auto* root=parsing_.roots[i];
            const auto* abi=parsing_.abi[i];
            if(!parsing_.keys[i]||!parsing_.traits[i]||!root||!abi||!f||!parsing_.predicates[i]||
               root->demand_mark||!roots.insert(root).second||!instances.insert(f).second||
               (i==1?abi!=parsing_.abi[0]:!providers.insert(abi).second)||
               !f->demand_node||f->demand_node->function!=f||!f->demand_node->call)return false;
            expected.insert(f);
            expected.insert(abi);
            ViewSet targets;
            targets.insert(parsing_.slot);
            targets.insert(parsing_.c_str);
            targets.insert(parsing_.invalid);
            targets.insert(parsing_.range);
            if(targets.size()!=4||!view_demand_list(f->demands,targets,false))return false;
        }
        for(const auto* f:providers)
            if(f->odr_use_observations!=string_parse_calls(f)||!f->demand_node||
               f->demand_node->function!=f||f->demand_node->call)return false;
        const auto dependency=[&](const FunctionEntity* f) {
            return f==parsing_.slot||f==parsing_.c_str||f==parsing_.invalid||f==parsing_.range;
        };
        for(const auto* f:{parsing_.slot,parsing_.c_str,parsing_.invalid,parsing_.range})
            if(f->odr_use_observations!=string_parse_calls(f)||!f->demand_node||
               f->demand_node->function!=f||!f->demand_node->call)return false;
        const auto own=[&](const FunctionEntity* f) {
            return f&&(f==pattern||f->primary==pattern||roots.contains(f)||providers.contains(f));
        };
        for(const auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function||dependency(n->function))return false;
            if(own(n->function)&&(n->call!=instances.contains(n->function)||
               n->function->demand_node!=n||!expected.erase(n->function)))return false;
        }
        if(!expected.empty())return false;
        auto pending=parsing_.edges;
        for(const auto& edge:*uses) {
            if(!own(edge.caller)&&!own(edge.target)&&!dependency(edge.target))continue;
            bool hit=false;
            for(auto& known:pending) {
                if(!step(UINT32_MAX))return false;
                if(!parse_same(known,edge))continue;
                known=pending.back();pending.pop_back();hit=true;break;
            }
            if(!hit)return false;
        }
        return pending.empty();
    }
    bool string_parse_finish() {
        if(!parsing_.pattern)return parsing_.edges.empty();
        if(!string_parse_audit()||!string_parse_dependencies(parsing_.c_str,parsing_.invalid,parsing_.range))
            return false;
        for(const auto* f:parsing_.roots)out_.dormant_decimal_methods.push_back(f);
        for(const auto* f:parsing_.cases)out_.dormant_decimal_methods.push_back(f);
        // Two roots use the same long-returning provider. Keep exactly
        // one physical absence obligation for each distinct C symbol.
        for(unsigned i=0;i<8;++i)if(i!=1)out_.dormant_decimal_methods.push_back(parsing_.abi[i]);
        out_.dormant_decimal_methods.push_back(parsing_.slot);
        parsing_.finished=true;
        return true;
    }

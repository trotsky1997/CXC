// SPDX-License-Identifier: Apache-2.0
// Three already-selected, never emitted, floating conversions. Their
// callers, selected template bodies and callback types are distinct.
// Each consuming checker must account for the relevant raw uses again.
    struct StringFP {
        const FunctionEntity* pattern=nullptr;
        const Binding* alias=nullptr;
        const FunctionEntity *counted=nullptr,*data=nullptr,*move=nullptr;
        const FunctionEntity *roots[3]{},*instances[3]{},*emit[3]{};
        std::vector<Analyzer::NativeFunctionUse> edges;
        bool keys[3]{},audited=false;
    } string_fp_;
    bool string_fp_observed(const Analyzer::NativeFunctionUse& edge) const {
        for(const auto& known:string_fp_.edges)if(render_same(known,edge))return true;
        return false;
    }
    unsigned string_fp_calls(const FunctionEntity* target) const {
        unsigned count=0;
        for(const auto& known:string_fp_.edges)if(known.target==target)++count;
        return count;
    }
    bool string_fp_emit(const Analyzer::NativeFunctionUse& edge) const {
        for(const auto* f:string_fp_.emit)
            if(f&&edge.target==f)return string_fp_observed(edge);
        return false;
    }
    bool string_fp_edge(const FunctionEntity* caller,const FunctionEntity* target,const Expr* call) {
        if(!caller||!target||!target->odr_use_observations||target->odr_use_observations==UINT8_MAX||
           target->used||target->deleted||target->is_virtual||target->contracts||
           target->constructor!=(call==nullptr)||string_fp_.audited||string_fp_.edges.size()>=23||
           (call&&(!call->facts||call->facts->entity!=target||!(call->facts->flags&kDirectCall))))return false;
        const Analyzer::NativeFunctionUse edge{caller,target,true,call};
        if(string_fp_observed(edge))return false;
        string_fp_.edges.push_back(edge);
        return true;
    }
    bool string_fp_key(const SpecializationKey& key,const Entity* e) {
        if(!string_fp_.pattern||key.primary!=string_fp_.pattern)return true;
        if(!e||key.count!=2||!key.arguments)return false;
        for(unsigned i=0;i<3;++i) {
            const auto* f=string_fp_.instances[i];
            if(f!=e)continue;
            if(string_fp_.keys[i]||f->primary!=key.primary||key.arguments!=ArgumentsOf(f)||
               !same_type(key.arguments[0],formatting_.entries[i==2].instance->type)||
               !same_type(key.arguments[1],f->type->params[0]))return false;
            string_fp_.keys[i]=true;
            return true;
        }
        return false;
    }
    bool string_fp_alias(const Scope* lexical,const Name* name,const Binding* alias,uint32_t depth) {
        if(!alias||!alias->declared_in||!alias->name||alias->hidden||alias->invisible||alias->introduced_by_using||
           (depth?!element_namespace(lexical,name,alias->declared_in,depth):
                   lexical!=alias->declared_in||!expected_param_name(name,alias->name))||!invoke_component(name->last(),0)||
           name->last().identifier!=alias->name)return false;
        const auto* slot=graph_.names.find(alias->declared_in,alias->name);
        return slot&&slot->type==alias&&!slot->value&&!slot->functions;
    }
    bool string_fp_common(const FunctionEntity* f,const Binding* alias,bool member) {
        if(!f||!alias||!f->defined||!f->is_inline||f->inline_member!=member||f->member!=member||
           f->is_static!=member||f->is_constexpr||f->is_consteval||f->nothrow||f->noexcept_pending||
           f->c_linkage||f->internal_linkage||f->is_operator||f->implicit||f->explicit_object||
           f->constructor||f->destructor||f->is_virtual||f->used||f->defaulted||f->deleted||f->always_inline||
           f->gnu_inline||f->naked||f->noreturn||f->unavailable||f->overloadable||f->explicit_instantiation||
           f->explicit_specialization||f->extern_instantiation||f->default_arguments||f->contracts||
           f->constraint_predicate||f->unanalyzed_body||!f->scope||f->scope->kind!=ScopeKind::Function||
           f->scope->entity!=f||!f->body||!f->body->body||f->body->ctor_initializer||f->body->try_block||
           f->body->reserved_call||!f->parameters||f->parameters->ellipsis||f->parameters->has_defaults||
           f->parameters->parameters.size!=1||!f->type||f->type->kind!=TypeKind::Function||
           !f->type->params||f->type->param_count!=1||f->type->variadic||f->type->function_cv||
           !same_type(f->type->element,alias->type))return false;
        return true;
    }
    bool string_fp_signature(const FunctionDecl& d,const FunctionEntity* f,const Binding* alias,bool member) {
        if(!string_fp_common(f,alias,member)||!f->name||f->denotes||f->scope->directives||
           graph_.symbol_attributes(f)||graph_.asm_label(f)||!isolated_at(f->owner,f->definition_ordinal)||
           d.attributes||f->body->body!=d.body.body||
           f->definition_location!=d.location+1||!d.declared||d.declared->kind!=BindingKind::Function||
           d.declared->entity!=f||d.declared->name!=f->name||function(d.declared)!=f||
           !probe_name(d.declarator,d.declared,f->owner,true)||d.specifiers.size!=2||
           !search_word(d.specifiers[0],member?TokenKind::KW_STATIC:TokenKind::KW_INLINE)||
           d.specifiers[1].kind!=DeclSpecKind::Name||
           !string_fp_alias(f->owner,d.specifiers[1].name,alias,member?1:0))return false;
        const auto& suffix=d.declarator->suffixes[0];
        const auto* param=f->parameters->parameters[0];
        const auto* b=f->scope->bindings;
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=f->parameters||
           !suffix.qualifiers.empty()||RequiresClause(&suffix)||!param||param->explicit_object||param->default_argument||
           !b||b->next||!exchange_parameter(f->scope,b,b->name,f->type->params[0])||
           !probe_name(param->declarator,b,f->scope,false))return false;
        const auto* set=graph_.names.find(f->owner,f->name);
        unsigned count=0;
        for(const auto* n=set?set->functions:nullptr;n;n=n->next) {
            if(!step(d.location)||!n->binding||!function(n->binding)||(member&&n->binding!=d.declared))return false;
            if(n->binding==d.declared)++count;
        }
        return count==1;
    }
    bool string_fp_primary(const TemplateDecl& t,const ClassEntity* owner,const Binding* alias,
                           const FunctionEntity* counted,const FunctionEntity* data) {
        if(string_fp_.pattern||edition_<26||summaries_||allocation_role_||grouped_observation_||
           unexpected_enrolled_||expected_provider_witness_||analyzer_.c_source()||!formatting_.full||
           !floats_.extended||!floats_.functions[2]||!owner||!owner->scope||!alias||!checked_type(alias->type)||
           alias->type->kind!=TypeKind::Class||alias->type->cv||!counted||!data||
           !t.parameters||t.parameters->parameters.size!=2||TemplateConstraint(t)||
           !t.declaration||t.declaration->kind!=DeclKind::Function)return false;
        const auto* c=ClassOf(alias->type);
        if(!c||!c->scope||!counted->constructor||counted->owner!=c->scope||
           data->owner!=c->scope||!data->has_implicit_object()||!checked_type(data->type)||
           data->type->param_count||data->type->function_cv||!data->nothrow||
           !search_type(data->type->element,SearchType::Mutable)||!units_.policy||
           !checked_type(counted->type)||counted->type->param_count!=3||!counted->type->params||
           !same_type(counted->type->params[0],decimal_.size)||
           !search_type(counted->type->params[1],SearchType::PlainChar)||
           !counted->default_arguments||counted->default_arguments[0]||counted->default_arguments[1]||
           !counted->default_arguments[2])return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=d.declared?function(d.declared):nullptr;
        if(!string_fp_signature(d,f,alias,true)||f->owner!=owner->scope||
           !f->templated||f->primary||f->instantiated||f->odr_use_observations||f->demand_node||
           f->definition_demanded||f->demands||f->last_demand||f->body->body->items.size!=8)return false;
        const auto* h=HeadOf(f);
        const auto* scope=f->template_parameters;
        const ConstraintPredicate* guard=nullptr;
        if(!h||h->count!=2||h->trailing_pack!=2||!h->parameters||!h->defaults||!h->default_scopes||
           !scope||scope!=f->scope->parent||scope->parent!=owner->scope||scope->kind!=ScopeKind::TemplateParameters||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,guard)||guard)return false;
        const auto* p=h->parameters[0];
        const auto* w=t.parameters->parameters[0];
        if(!w||w->kind!=TemplateParameterKind::Type||!w->name||w->pack||w->default_value||
           !p||p->non_type||p->template_template||p->pack||p->index||p->name!=w->name||p->owner!=scope||
           !checked_type(p->type)||p->type->kind!=TypeKind::TemplateParameter||p->type->cv||!p->canonical||
           !w->default_type||w->default_type!=h->defaults[0]||h->default_scopes[0]!=scope||
           (h->default_values&&h->default_values[0])||
           !string_fp_alias(scope,transform_name(w->default_type),formatting_.entries[0].alias,3))return false;
        const auto* slot=graph_.names.find(scope,p->name);
        const auto* u=h->parameters[1];
        if(!slot||!slot->type||slot->type->entity!=p||slot->type->declared_in!=scope||!same_type(slot->type->type,p->type)||
           !selector_type_head(t.parameters->parameters[1],u,scope,1,false,h->defaults[1],
                               h->default_values?h->default_values[1]:nullptr)||
           u->owner!=scope||h->default_scopes[1]||!same_type(u->type,f->type->params[0]))return false;
        const auto& param=f->parameters->parameters[0]->specifiers;
        if(param.size!=1||param[0].kind!=DeclSpecKind::Name||!expected_param_name(param[0].name,u->name))return false;
        string_fp_.pattern=f;
        string_fp_.alias=alias;
        string_fp_.counted=counted;
        string_fp_.data=data;
        return true;
    }
    struct FPLocal {
        const SimpleDecl* decl;
        const InitDeclarator* init;
        const VariableEntity* var;
        const Expr* value;
    };
    bool string_fp_local(FPLocal& local,const Stmt* s,const FunctionEntity* f,unsigned args,bool pointer=false) {
        const auto* d=iterator_declaration(s,DeclKind::Simple);
        if(!d||s->selection_init)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(decl.attributes||decl.decomposition||decl.declarators.size!=1)return false;
        const auto& x=decl.declarators[0];
        const auto* b=x.declared;
        if(!b||b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
           !b->name||b->name!=b->entity->name||!b->declared_in||b->declared_in->kind!=ScopeKind::Block||
           b->entity->owner!=b->declared_in||b->introduced_by_using||b->hidden||b->invisible||
           !enclosing_scope(f->scope,b->declared_in)||!same_type(b->type,b->entity->type)||
           !automatic(b->entity)||!x.initializer||x.initializer->arguments.size!=args||
           (args?(x.initializer->kind!=InitializerKind::Parenthesized||x.initializer->expression):
                 !writer_variable(&x)))return false;
        const auto* slot=graph_.names.find(b->declared_in,b->name);
        if(!slot||slot->value!=b||slot->functions||slot->type)return false;
        if(pointer) {
            if(!cast_reference_declarator(x.declarator,TokenKind::OP_STAR,false,false)||
               !expected_param_name(x.declarator->name,b->name))return false;
        }else if(!probe_name(x.declarator,b,b->declared_in,false))return false;
        auto* v=static_cast<const VariableEntity*>(b->entity);
        if(v->member||v->is_extern||v->is_static||v->is_thread_local||v->is_mutable||v->is_constexpr||
           v->alignment_request||v->structured_binding||v->c_scope_cleanup||bool(v->constructor)!=bool(args))return false;
        local={&decl,&x,v,args?x.initializer->arguments[0]:x.initializer->expression};
        return local.value!=nullptr;
    }
    bool string_fp_member(const Expr* e,const VariableEntity* base,const Entity* target,bool field) {
        if(!target||!e||e->kind!=ExprKind::Member||e->adl_only||e->explicit_c_extension||
           !e->facts||e->facts->entity!=target)return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        if(m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,target->name)||
           !writer_id(m.base,base,true)||!render_value(m.base)||m.base->facts->conversion||
           !same_type(m.base->facts->type,base->type))return false;
        const auto* cv=e->facts->conversion;
        if(field)return render_value(e)&&e->facts->category==ValueCategory::LValue&&
            e->facts->type->cv==kConst&&search_type(e->facts->type->unqualified,SearchType::Bool)&&
            cv&&cv->form==ConversionForm::Standard&&cv->first==LvalueTransform::LvalueToRvalue;
        return (e->facts->flags&~uint32_t(kDependentUse|kValueDependentUse))==kBoundMember&&
            cv&&cv->form==ConversionForm::Reference&&cv->implicit_object&&!cv->argument&&!cv->after&&
            !cv->constructor&&!cv->ambiguous&&!cv->temporary&&same_type(cv->result,base->type);
    }
    bool string_fp_sign(const Stmt* s,const VariableEntity* body,const VariableEntity* bit,const VariableEntity* cursor) {
        using K=TokenKind;
        const auto* test=emit_branch(s);
        if(!test||!string_fp_member(test->condition.expression,body,bit,true)||
           !writer_scalar(test->condition.expression,LvalueTransform::LvalueToRvalue))return false;
        const auto* assign=expected_binary(search_expr(test->then_branch),K::OP_ASS,ExprKind::Assign);
        if(!assign||assign->alternative||!assign->facts||assign->facts->flags||assign->facts->entity||
           !search_type(assign->facts->type,SearchType::PlainChar)||!expected_literal(assign->right,"'-'")||
           !writer_scalar(assign->right)||!search_type(assign->right->facts->type,SearchType::PlainChar))return false;
        const auto* dst=writer_unary(assign->left,K::OP_STAR);
        const auto* next=dst?writer_unary(dst->operand,K::OP_INC,true):nullptr;
        return next&&writer_id(next->operand,cursor,true)&&same_type(next->operand->facts->type,cursor->type)&&
            same_type(next->facts->type,cursor->type)&&search_type(dst->facts->type,SearchType::PlainChar);
    }
    bool string_fp_move(const Expr* e,const VariableEntity* v) {
        const auto* x=e?e->facts:nullptr;
        const auto* cv=x?x->conversion:nullptr;
        const auto* a=cv?cv->argument:nullptr;
        // The implicit move slot is null for a user-defined move.
        // Bind the selected constructor, then require the independently
        // checked owner to confirm its identity at final reconciliation.
        const auto* m=cv?cv->constructor:nullptr;
        if(!m||!m->constructor||!m->nothrow||m->owner!=string_fp_.counted->owner||
           (string_fp_.move&&string_fp_.move!=m))return false;
        string_fp_.move=m;
        return x&&e->kind==ExprKind::Id&&unqualified_id(e,v->name)&&!e->adl_only&&!e->explicit_c_extension&&
            x->entity==v&&!x->flags&&x->category==ValueCategory::XValue&&same_type(x->type,v->type)&&
            a&&cv->constructor==m&&cv->form==ConversionForm::Standard&&!cv->after&&!cv->ambiguous&&!cv->temporary&&
            cv->first==LvalueTransform::None&&cv->second==ValueConversion::None&&
            same_type(cv->target,v->type)&&same_type(cv->result,v->type)&&a->form==ConversionForm::Reference&&
            !a->argument&&!a->constructor&&!a->after&&!a->ambiguous&&a->rvalue_reference&&!a->temporary&&
            checked_type(m->type)&&m->type->param_count==1&&same_type(a->target,m->type->params[0])&&
            a->target->kind==TypeKind::RValueReference&&same_type(a->target->element,v->type)&&same_type(a->result,v->type);
    }
    // Each selected body must come from this exact primary. Reject any
    // extra statements, even if their source would be dormant in a clone.
    bool string_fp_instance(const FunctionEntity* f,unsigned i,const Type* arg) {
        using K=TokenKind;
        const auto* p=string_fp_.pattern;
        auto& entry=formatting_.entries[i==2];
        if(!string_fp_common(f,string_fp_.alias,true)||f->owner!=p->owner||f->name!=p->name||f->primary!=p||
           f->definition_location!=p->definition_location||f->parameters!=p->parameters||f->body->body==p->body->body||
           f->templated||!f->instantiated||f->instantiation!=FactState::Done||!f->definition_demanded||
           f->odr_use_observations!=1||!f->demand_node||HeadOf(f)||f->template_parameters||PatternOf(f)||
           !checked_type(f->type)||!same_type(f->type->params[0],arg)||!explicit_abi_supported(f)||
           !ArgumentsOf(f)||f->denotes||f->scope->directives||
           graph_.symbol_attributes(f)||graph_.asm_label(f))return false;
        const auto* param=f->scope->bindings;
        if(!param||param->next||param->name!=p->scope->bindings->name||
           !exchange_parameter(f->scope,param,param->name,arg))return false;
        const auto& s=f->body->body->items;
        if(s.size!=8)return false;
        for(unsigned n=0;n<8;++n) {
            const auto* raw=p->body->body->items[n];
            if(!s[n]||!raw||raw==s[n]||raw->selection_init||s[n]->selection_init||
               raw->kind!=s[n]->kind||raw->location!=s[n]->location)return false;
        }
        FPLocal body{},count{},result{},next{},copy{};
        if(!string_fp_local(body,s[0],f,1)||!string_fp_local(count,s[1],f,0)||
           !string_fp_local(result,s[2],f,2)||!string_fp_local(next,s[3],f,0,true)||
           !string_fp_local(copy,s[5],f,0))return false;
        const auto* scope=body.var->owner;
        if(count.var->owner!=scope||result.var->owner!=scope||next.var->owner!=scope||copy.var->owner!=scope||
           body.decl->specifiers.size!=2||!search_word(body.decl->specifiers[0],K::KW_CONST)||
           !view_named(body.decl->specifiers[1],HeadOf(p)->parameters[0]->name)||
           body.var->type->cv!=kConst||!same_type(body.var->type->unqualified,entry.instance->type)||
           !writer_id(body.value,param->entity,true)||!same_type(body.value->facts->type,arg))return false;
        if(i==2) {
            const auto* ctor=floats_.extended->copy_constructor;
            if(!trivial_transfer(floats_.extended,ctor,false,true)||!render_value(body.value,ctor)||
               !string_fp_edge(f,ctor,nullptr))return false;
        }else if(!writer_scalar(body.value,LvalueTransform::LvalueToRvalue))return false;
        const auto* sum=expected_binary(count.value,K::OP_PLUS);
        if(count.decl->specifiers.size!=2||!search_word(count.decl->specifiers[0],K::KW_CONST)||
           !unit_size_name(count.decl->specifiers[1],scope,decimal_.size)||count.var->type->cv!=kConst||
           !same_type(count.var->type->unqualified,decimal_.size)||!sum||sum->alternative||!render_value(sum)||
           sum->facts->entity||!writer_scalar(sum)||!same_type(sum->facts->type,decimal_.size)||
           !render_enroll(f,body.var,sum->left)||!writer_scalar(sum->left)||
           !string_fp_edge(f,body.var->constructor,nullptr)||!string_fp_edge(f,entry.length,sum->left))return false;
        const auto* negative=entry.frame.get(EmitSlot::Negative);
        if(!string_fp_member(sum->right,body.var,negative,true)||
           sum->right->facts->conversion->second!=ValueConversion::IntegralConversion||
           !same_type(sum->right->facts->conversion->result,decimal_.size))return false;
        const auto* fill=result.init->initializer->arguments[1];
        if(result.decl->specifiers.size!=1||result.decl->specifiers[0].kind!=DeclSpecKind::Name||
           !string_fp_alias(scope,result.decl->specifiers[0].name,string_fp_.alias,1)||
           !same_type(result.var->type,string_fp_.alias->type)||result.var->constructor!=string_fp_.counted||
           !writer_id(result.value,count.var,true)||!writer_scalar(result.value,LvalueTransform::LvalueToRvalue)||
           !same_type(result.value->facts->conversion->result,decimal_.size)||
           !expected_literal(fill,"'\\0'")||!writer_scalar(fill)||!search_type(fill->facts->type,SearchType::PlainChar)||
           !string_fp_edge(f,string_fp_.counted,nullptr))return false;
        const auto* get=writer_call(next.value,0,string_fp_.data);
        if(!get||next.decl->specifiers.size!=1||!search_word(next.decl->specifiers[0],K::KW_CHAR)||
           !search_type(next.var->type,SearchType::Mutable)||!same_type(next.value->facts->type,next.var->type)||
           !writer_scalar(next.value)||!string_fp_member(get->callee,result.var,string_fp_.data,false)||
           !string_fp_edge(f,string_fp_.data,next.value)||!string_fp_sign(s[4],body.var,negative,next.var))return false;
        if(copy.decl->specifiers.size!=1||!search_word(copy.decl->specifiers[0],K::KW_AUTO))return false;
        const auto* sink=writer_sink(*copy.init,copy.var,next.var,true);
        const auto* invoke=search_expr(s[6]);
        const auto* emit=writer_selected(invoke);
        const auto* call=writer_call(invoke,1,emit);
        if(!sink||!emit||!call||!IsVoid(call->facts->type)||call->facts->conversion||emit->primary!=entry.method||
           !string_fp_member(call->callee,body.var,emit,false)||!writer_id(call->arguments[0],copy.var,true)||
           !render_value(call->arguments[0])||!call->arguments[0]->facts->conversion||
           !emit_enroll(emit,sink,copy.var->type)||
           !same_type(call->arguments[0]->facts->conversion->target,emit->type->params[0])||
           !string_fp_edge(f,emit,invoke)||!string_fp_move(inert_return(s[7]),result.var)||
           !string_fp_edge(f,string_fp_.move,nullptr))return false;
        string_fp_.emit[i]=emit;
        return true;
    }
    bool string_fp_call(const CallExpr* call,const FunctionEntity* target,const Scope* lexical,bool reader,bool exact) {
        if(!call||!target||call->callee->kind!=ExprKind::Id||call->callee->facts->entity!=target||
           call->callee->facts->flags||call->callee->facts->conversion||call->callee->adl_only||
           !same_type(call->callee->facts->type,target->type)||!same_type(call->facts->type,target->type->element)||
           call->facts->flags!=kDirectCall||!writer_scalar(call))return false;
        const auto* n=static_cast<const IdExpr*>(call->callee)->name;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=4||
           !invoke_component(n->last(),exact?1:0)||n->last().identifier!=target->name)return false;
        if(reader)return !exact&&element_namespace(lexical,n,target->owner,3);
        const auto* first=invoke_namespace(graph_.global,n->components[0]);
        const auto* outer=first?invoke_namespace(first,n->components[1]):nullptr;
        if(!outer||!element_lookup(lexical,graph_.global,n->components[0].identifier,n->location)||
           !invoke_component(n->components[2],0)||!target->owner||target->owner->parent!=outer)return false;
        const auto* lookup=graph_.names.find(outer,n->components[2].identifier);
        const auto* tag=lookup?lookup->tag:nullptr;
        if(!tag||lookup->type!=tag||lookup->value||tag->declared_in!=outer||tag->entity!=target->owner->entity)
            return false;
        if(!exact)return true;
        const auto& a=n->last().arguments[0];
        if(a.pack)return false;
        const auto* name=a.type?transform_name(a.type):
            a.expression&&a.expression->kind==ExprKind::Id?static_cast<const IdExpr*>(a.expression)->name:nullptr;
        return string_fp_alias(lexical,name,formatting_.entries[1].alias,3);
    }
    bool string_fp_root(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        using K=TokenKind;using F=FundamentalType;
        if(!string_fp_.pattern||!f||f->owner!=owner||owner!=string_fp_.alias->declared_in||
           !f->type||f->type->kind!=TypeKind::Function||f->type->param_count!=1||!f->type->params||
           !same_type(f->type->element,string_fp_.alias->type))return false;
        const auto* t=f->type->params[0];
        const unsigned i=float_fundamental(t,F::Float)?0:float_fundamental(t,F::Double)?1:
                         float_fundamental(t,F::LongDouble)?2:3;
        if(i==3||string_fp_.roots[i]||f->primary||f->instantiated||f->templated||f->odr_use_observations||
           f->definition_demanded||f->demand_node||f->demands||f->last_demand||
           !explicit_abi_supported(f)||!binding_identity(d.declared)||
           !string_fp_signature(d,f,string_fp_.alias,false)||f->scope->parent!=owner||
           f->body->body->items.size!=1)return false;
        for(const auto* r:string_fp_.roots)if(r&&r->name!=f->name)return false;
        const bool extended=i==2;
        const auto& words=f->parameters->parameters[0]->specifiers;
        if(words.size!=1u+extended||(extended&&!search_word(words[0],K::KW_LONG))||
           !search_word(words[extended],i?K::KW_DOUBLE:K::KW_FLOAT))return false;
        const auto* e=inert_return(f->body->body->items[0]);
        const auto* target=writer_selected(e);
        const auto* call=writer_call(e,1,target);
        if(!target||target->primary!=string_fp_.pattern||!string_fp_call(call,target,f->scope,false,extended))
            return false;
        const auto* value=call->arguments[0];
        if(extended) {
            const auto* reader=floats_.functions[2];
            const auto* bits=writer_call(value,1,reader);
            if(!string_fp_call(bits,reader,f->scope,true,false)||!string_fp_edge(f,reader,bits))return false;
            value=bits->arguments[0];
        }
        if(!writer_id(value,f->scope->bindings->entity,true)||!writer_scalar(value,LvalueTransform::LvalueToRvalue)||
           !same_type(value->facts->type,t)||!string_fp_instance(target,i,extended?floats_.extended->type:t)||
           !string_fp_edge(f,target,call))return false;
        string_fp_.roots[i]=f;
        string_fp_.instances[i]=target;
        return true;
    }
    // Do not infer demand multiplicity from the per-function demand
    // lists. The log preserves calls that share the same coalesced node.
    bool string_fp_audit() {
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_||string_fp_.audited||string_fp_.edges.size()!=23)return false;
        budget_-=uses->size();
        ViewSet roots,instances,expected;
        for(unsigned i=0;i<3;++i) {
            const auto* r=string_fp_.roots[i];
            const auto* f=string_fp_.instances[i];
            if(!r||!f||!string_fp_.keys[i]||!roots.insert(r).second||!instances.insert(f).second||
               !rendering_.clients.contains(f)||!emit_instances_.contains(string_fp_.emit[i]))return false;
            ViewSet targets;
            for(const auto& edge:string_fp_.edges)if(edge.caller==f)targets.insert(edge.target);
            if(targets.size()!=6u+(i==2)||!view_demand_list(f->demands,targets,false))return false;
            expected.insert(f);
        }
        expected.insert(floats_.functions[2]);
        for(const auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function||roots.contains(n->function)||n->function==string_fp_.pattern)return false;
            if(n->function!=floats_.functions[2]&&!instances.contains(n->function))continue;
            if(!n->call||!expected.erase(n->function))return false;
        }
        if(!expected.empty())return false;
        auto pending=string_fp_.edges;
        const auto own=[&](const FunctionEntity* f) {
            return f&&(f==string_fp_.pattern||f->primary==string_fp_.pattern||roots.contains(f));
        };
        for(const auto& edge:*uses) {
            if(!own(edge.caller)&&!own(edge.target))continue;
            bool matched=false;
            for(auto& known:pending) {
                if(!step(UINT32_MAX))return false;
                if(!render_same(known,edge))continue;
                known=pending.back();
                pending.pop_back();
                matched=true;
                break;
            }
            if(!matched)return false;
        }
        if(!pending.empty())return false;
        string_fp_.audited=true;
        return true;
    }
    bool string_fp_finish() {
        if(!string_fp_.pattern)return string_fp_.edges.empty();
        if(!string_fp_audit()||!string_fp_dependencies(string_fp_.counted,string_fp_.data,string_fp_.move))return false;
        for(const auto* f:string_fp_.roots)out_.dormant_decimal_methods.push_back(f);
        for(const auto* f:string_fp_.instances)out_.dormant_decimal_methods.push_back(f);
        return true;
    }

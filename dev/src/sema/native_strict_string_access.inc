// SPDX-License-Identifier: Apache-2.0
// A closed, non-emitting integer-to-string conversion family. Keep the
// unsigned split, 21-byte suffix and storage owner tied to the same
// declarations. A real use of any helper needs a runtime proof instead.
    struct StringAccess {
        const ClassEntity* owner=nullptr;
        const VariableEntity* storage=nullptr;
        const FunctionEntity *tail=nullptr,*init=nullptr,*assign=nullptr,*assign_from=nullptr;
        const FunctionEntity *append=nullptr,*fail=nullptr,*length=nullptr;
        const FunctionEntity *methods[5]{},*roots[6]{};
        std::vector<Analyzer::NativeFunctionUse> edges;
        bool definition=false,finished=false;
    } strings_;
    bool string_access_observed(const Analyzer::NativeFunctionUse& edge) const {
        for(const auto& known:strings_.edges)if(render_same(known,edge))return true;
        return false;
    }
    unsigned string_access_calls(const FunctionEntity* f) const {
        unsigned count=0;
        for(const auto& known:strings_.edges)if(known.target==f)++count;
        return count;
    }
    bool string_access_edge(const FunctionEntity* f,const FunctionEntity* g,const Expr* call) {
        if(!f||!g||g->constructor!=(call==nullptr)||g->used||g->deleted||g->is_virtual||g->contracts||
           !g->odr_use_observations||g->odr_use_observations==UINT8_MAX||strings_.finished||
           strings_.edges.size()>=16||(call&&(writer_selected(call)!=g||call->facts->flags!=kDirectCall)))return false;
        const Analyzer::NativeFunctionUse edge{f,g,true,call};
        if(string_access_observed(edge))return false;
        strings_.edges.push_back(edge);
        return true;
    }
    using AccessWords=std::initializer_list<TokenKind>;
    static bool access_words(const Slice<DeclSpecifier>& spec,AccessWords words) {
        if(spec.size!=words.size())return false;
        unsigned i=0;
        for(const auto k:words)if(!search_word(spec[i++],k))return false;
        return true;
    }
    bool access_signature(const FunctionDecl& d,const FunctionEntity* f,const Scope* scope,unsigned count,
                          bool member,bool nothrow) {
        if(!f||!f->defined||!f->is_inline||f->inline_member!=member||f->member!=member||f->is_static!=member||
           f->nothrow!=nothrow||f->noexcept_pending||f->is_constexpr||f->is_consteval||f->c_linkage||f->denotes||
           f->internal_linkage||f->is_operator||f->implicit||f->explicit_object||f->constructor||f->destructor||
           f->is_virtual||f->used||f->defaulted||f->deleted||f->always_inline||f->gnu_inline||f->naked||
           f->noreturn||f->unavailable||f->overloadable||f->explicit_instantiation||f->explicit_specialization||
           f->extern_instantiation||f->default_arguments||f->contracts||f->constraint_predicate||f->unanalyzed_body||
           f->primary||f->instantiated||f->templated||f->definition_demanded||!f->name||
           !f->scope||f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||f->scope->directives||
           f->scope->parent!=scope||f->owner!=scope||!f->body||!f->body->body||f->body->body!=d.body.body||
           f->body->ctor_initializer||f->body->try_block||f->body->reserved_call||f->definition_location!=d.location+1||
           d.attributes||graph_.symbol_attributes(f)||graph_.asm_label(f)||!explicit_abi_supported(f)||
           !d.declared||d.declared->kind!=BindingKind::Function||d.declared->entity!=f||!binding_identity(d.declared)||
           d.declared->name!=f->name||!probe_name(d.declarator,d.declared,scope,true)||
           !f->parameters||f->parameters->ellipsis||f->parameters->has_defaults||
           f->parameters->parameters.size!=count||!checked_type(f->type)||f->type->kind!=TypeKind::Function||
           !f->type->params||f->type->param_count!=count||f->type->variadic||f->type->function_cv||
           !checked_type(f->type->element)||!isolated_at(scope,f->definition_ordinal))return false;
        const auto& sig=d.declarator->suffixes[0];
        if(sig.kind!=DeclaratorSuffixKind::Function||sig.parameters!=f->parameters||RequiresClause(&sig)||
           sig.qualifiers.size!=unsigned(nothrow))return false;
        if(nothrow&&(sig.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||sig.qualifiers[0].has_operand||
                    sig.qualifiers[0].noexcept_operand))return false;
        auto* b=f->scope->bindings;
        for(unsigned i=0;i<count;++i) {
            const auto* x=f->parameters->parameters[i];
            if(!b||!x||x->explicit_object||x->default_argument||!x->declarator||
               !exchange_parameter(f->scope,b,b->name,f->type->params[i]))return false;
            b=b->next;
        }
        const auto* names=graph_.names.find(scope,f->name);
        return !b&&names&&names->functions&&names->functions->binding==d.declared&&!names->functions->next;
    }
    bool access_bound(const Declarator* decl,const Type* type,const Identifier* id,bool reference) {
        using K=TokenKind;
        if(!decl||decl->abstract||decl->attributes||decl->pack!=PackPosition::None||decl->c_prototype_star||
           decl->c_nested_type_attributes||!decl->pointers.empty()||decl->suffixes.size!=1||
           !checked_type(type)||type->kind!=TypeKind::Array||type->cv||type->owner||type->runtime_array()||
           !type->constant_array_bound()||type->bound!=21||!search_type(type->element,SearchType::PlainChar))
            return false;
        const auto& dim=decl->suffixes[0];
        if(dim.kind!=DeclaratorSuffixKind::Array||dim.array_cv||dim.array_static||dim.array_star||
           !expected_literal(dim.bound,"21"))return false;
        if(reference)return !decl->name&&cast_reference_declarator(decl->nested,K::OP_AMP,false,false)&&
            expected_param_name(decl->nested->name,id);
        return !decl->nested&&expected_param_name(decl->name,id);
    }
    bool access_const(const Expr* e,std::string_view spelling,FundamentalType type) {
        return e&&e->kind==ExprKind::Literal&&expected_literal(e,spelling)&&render_value(e)&&
            !e->facts->entity&&e->facts->category==ValueCategory::PRValue&&float_fundamental(e->facts->type,type);
    }
    bool access_id(const Expr* e,const Entity* v,ValueConversion to=ValueConversion::None) {
        if(!writer_id(e,v,true)||!render_value(e)||!same_type(e->facts->type,v->type))return false;
        const auto* cv=e->facts->conversion;
        return cv&&cv->form==ConversionForm::Standard&&cv->first==LvalueTransform::LvalueToRvalue&&
            cv->second==to&&!cv->qualification;
    }
    bool access_op(const Expr* e,FundamentalType t) {
        return render_value(e)&&!e->facts->entity&&!e->facts->flags&&float_fundamental(e->facts->type,t);
    }
    // A 64-bit unsigned magnitude needs at most 20 digits. Exactly one
    // predecrement precedes each store, then at most one more for a sign.
    // Each nonzero quotient is smaller; even zero performs the first store.
    bool access_store(const Stmt* s,const Entity* digits,const Entity* first,const Entity* magnitude) {
        using K=TokenKind;using F=FundamentalType;
        const auto* put=expected_binary(search_expr(s),K::OP_ASS,ExprKind::Assign);
        if(!put||put->alternative||!access_op(put,F::Char)||!put->left||put->left->kind!=ExprKind::Subscript||
           !access_op(put->left,F::Char)||put->left->facts->category!=ValueCategory::LValue)return false;
        const auto& dst=static_cast<const SubscriptExpr&>(*put->left);
        const auto* down=writer_unary(dst.index,K::OP_DEC);
        if(dst.extended_subscript||!dst.multi_arguments.empty()||!writer_id(dst.base,digits,true)||
           !writer_scalar(dst.base,LvalueTransform::ArrayToPointer)||
           !same_type(dst.base->facts->type,digits->type->element)||!down||
           !writer_scalar(down,LvalueTransform::LvalueToRvalue)||!access_op(down,F::UnsignedInt)||
           !writer_id(down->operand,first,true)||!same_type(down->operand->facts->type,first->type))return false;
        if(!magnitude)return access_const(put->right,"'-'",F::Char)&&writer_scalar(put->right);
        if(!put->right||put->right->kind!=ExprKind::Cast||!render_value(put->right)||
           !writer_scalar(put->right)||!float_fundamental(put->right->facts->type,F::Char))return false;
        const auto& cast=static_cast<const CastExpr&>(*put->right);
        const auto* plus=expected_binary(cast.operand,K::OP_PLUS);
        if(cast.cast!=K::KW_STATIC_CAST||!cast.type||!selector_empty_declarator(cast.type->declarator)||
           !access_words(cast.type->specifiers,{K::KW_CHAR})||!plus||plus->alternative||
           !access_op(plus,F::UnsignedLongLongInt)||!access_const(plus->left,"'0'",F::Char))return false;
        const auto* mod=expected_binary(plus->right,K::OP_MOD);
        return mod&&!mod->alternative&&access_op(mod,F::UnsignedLongLongInt)&&access_id(mod->left,magnitude)&&
            access_const(mod->right,"10ULL",F::UnsignedLongLongInt)&&writer_scalar(mod->right);
    }
    bool access_tail(const FunctionDecl& d,const FunctionEntity* f,const Scope* scope) {
        using K=TokenKind;using F=FundamentalType;
        if(strings_.tail||!tag_mode(scope)||grouped_observation_||!scope->parent||
           scope->parent->parent!=graph_.global||!access_words(d.specifiers,{K::KW_INLINE,K::KW_UNSIGNED})||
           !access_signature(d,f,scope,3,false,true)||!float_fundamental(f->type->element,F::UnsignedInt)||
           f->demands||f->last_demand)return false;
        const auto& params=f->parameters->parameters;
        const auto* digits=f->scope->bindings;
        const auto* magnitude=digits->next;
        const auto* negative=magnitude->next;
        const auto* t=digits->type;
        if(!access_words(params[0]->specifiers,{K::KW_CHAR})||t->kind!=TypeKind::LValueReference||
           !access_bound(params[0]->declarator,t->element,digits->name,true)||
           !access_words(params[1]->specifiers,{K::KW_UNSIGNED,K::KW_LONG,K::KW_LONG})||
           !probe_name(params[1]->declarator,magnitude,f->scope,false)||
           !float_fundamental(magnitude->type,F::UnsignedLongLongInt)||
           !access_words(params[2]->specifiers,{K::KW_BOOL})||
           !probe_name(params[2]->declarator,negative,f->scope,false)||!float_fundamental(negative->type,F::Bool))return false;
        const auto& s=f->body->body->items;
        if(s.size!=5)return false;
        const auto* assertion=static_cast<const StaticAssertDecl*>(iterator_declaration(s[0],DeclKind::StaticAssert));
        const auto* eq=assertion?expected_binary(assertion->condition,K::OP_EQ):nullptr;
        uint64_t bytes=0,align=0;
        if(!eq||assertion->has_message||assertion->user_defined_message||!eq->left||
           eq->left->kind!=ExprKind::Sizeof||!plain_prvalue(eq->left)||eq->left->facts->value!=8||
           !expected_literal(eq->right,"8")||!analyzer_.object_layout(magnitude->type,bytes,align)||bytes!=8||
           !bit_unsigned(static_cast<const SizeofExpr*>(eq->left)->type,4))return false;
        FPLocal first{};
        if(!string_fp_local(first,s[1],f,0)||!access_words(first.decl->specifiers,{K::KW_UNSIGNED})||
           !float_fundamental(first.var->type,F::UnsignedInt)||!access_const(first.value,"21",F::Int)||
           !s[2]||s[2]->kind!=StmtKind::Do||s[2]->selection_init)return false;
        const auto& loop=static_cast<const DoStmt&>(*s[2]);
        const auto* block=expansion_block(loop.body,2);
        if(!block||!access_store((*block)[0],digits->entity,first.var,magnitude->entity)||
           !access_id(loop.condition,magnitude->entity,ValueConversion::Boolean))return false;
        const auto* div=expected_binary(search_expr((*block)[1]),K::OP_DIVASS,ExprKind::Assign);
        const auto* sign=emit_branch(s[3]);
        const auto* result=inert_return(s[4]);
        if(!div||div->alternative||!access_op(div,F::UnsignedLongLongInt)||
           !writer_id(div->left,magnitude->entity,true)||!same_type(div->left->facts->type,magnitude->type)||
           !access_const(div->right,"10ULL",F::UnsignedLongLongInt)||!writer_scalar(div->right)||
           !sign||!access_id(sign->condition.expression,negative->entity)||
           !access_store(sign->then_branch,digits->entity,first.var,nullptr)||!result||result->kind!=ExprKind::Id||
           !unqualified_id(result,first.var->name)||!result->facts||result->facts->entity!=first.var||
           result->facts->category!=ValueCategory::XValue||!writer_scalar(result,LvalueTransform::LvalueToRvalue)||
           !same_type(result->facts->type,f->type->element))return false;
        ++out_.constant_value_checks;
        strings_.tail=f;
        return true;
    }
    bool access_owner_call(const Expr* e,const FunctionEntity* f,bool qualified) {
        if(!e||e->kind!=ExprKind::Id||e->adl_only||!f||!e->facts||e->facts->entity!=f||
           !same_type(e->facts->type,f->type)||e->facts->flags||e->facts->conversion)return false;
        const auto* n=static_cast<const IdExpr*>(e)->name;
        return qualified?element_namespace(strings_.owner->scope,n,f->owner,2)&&invoke_component(n->last(),0)&&
            n->last().identifier==f->name:expected_param_name(n,f->name);
    }
    bool access_storage(const Expr* e,const Entity* base,bool source) {
        if(!e||e->kind!=ExprKind::Member||!render_value(e)||e->facts->flags||
           e->facts->category!=ValueCategory::LValue||!e->facts->entity||
           e->facts->entity->kind!=EntityKind::Variable)return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        const auto* v=static_cast<const VariableEntity*>(e->facts->entity);
        const auto* c=ClassOf(string_fp_.alias->type);
        if(!v->member||v->owner!=c->scope||!v->data_member||v->bit_field||v->is_static||v->is_mutable||
           v->type->kind!=TypeKind::Class||v->type->cv||m.op!=TokenKind::OP_DOT||
           !expected_param_name(m.member,v->name)||!writer_id(m.base,base,true)||m.base->facts->flags||
           m.base->facts->conversion||!same_type(m.base->facts->type->unqualified,c->type)||
           m.base->facts->type->cv!=(source?kConst:0)||!same_type(e->facts->type->unqualified,v->type)||
           e->facts->type->cv!=m.base->facts->type->cv||bool(e->facts->conversion)!=source||
           (strings_.storage&&strings_.storage!=v))return false;
        strings_.storage=v;
        return true;
    }
    const CallExpr* access_write(const Expr* e,const FunctionEntity* f,const Entity* dst,
                                 const FunctionEntity*& role,bool whole=false) {
        const auto* target=writer_selected(e);
        const auto* call=writer_call(e,whole?1:2,target);
        if(!target||!target->has_implicit_object()||!target->nothrow||target->is_static||target->is_operator||
           !call||!writer_scalar(call)||!search_type(e->facts->type,SearchType::Bool)||
           call->callee->kind!=ExprKind::Member||call->callee->facts->entity!=target||
           call->callee->facts->flags!=kBoundMember||(role&&target!=role))return nullptr;
        const auto& m=static_cast<const MemberExpr&>(*call->callee);
        const auto* cv=m.facts->conversion;
        if(m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,target->name)||!access_storage(m.base,dst,false)||
           target->owner!=ClassOf(strings_.storage->type)->scope||!cv||cv->form!=ConversionForm::Reference||
           !cv->implicit_object||cv->argument||cv->after||cv->constructor||cv->temporary||cv->ambiguous||
           !same_type(cv->result,strings_.storage->type)||!string_access_edge(f,target,e))return nullptr;
        role=target;
        return call;
    }
    bool access_reference(const ParameterDeclaration& p,const Binding* b,const Scope* scope,bool source) {
        using K=TokenKind;
        const auto* t=b->type;
        const auto& words=p.specifiers;
        return t->kind==TypeKind::LValueReference&&checked_type(t->element)&&
            t->element->cv==(source?kConst:0)&&same_type(t->element->unqualified,string_fp_.alias->type)&&
            cast_reference_declarator(p.declarator,K::OP_AMP,false,false)&&expected_param_name(p.declarator->name,b->name)&&
            words.size==1u+source&&(!source||search_word(words[0],K::KW_CONST))&&words[source].kind==DeclSpecKind::Name&&
            string_fp_alias(scope,words[source].name,string_fp_.alias,1);
    }
    bool access_copy(const FunctionEntity* f,unsigned which) {
        using K=TokenKind;
        const auto& a=f->parameters->parameters;
        const auto* dst=f->scope->bindings;
        const auto* src=dst->next;
        const auto* n=src->next;
        const auto* ret=inert_return(f->body->body->items[0]);
        if(!access_reference(*a[0],dst,f->scope,false)||!ret)return false;
        if(which==2) {
            const auto* call=access_write(ret,f,dst->entity,strings_.assign_from,true);
            return call&&access_reference(*a[1],src,f->scope,true)&&access_storage(call->arguments[0],src->entity,true)&&
                call->arguments[0]->facts->conversion->form==ConversionForm::Reference&&
                same_type(call->arguments[0]->facts->conversion->target,strings_.assign_from->type->params[0]);
        }
        if(!access_words(a[1]->specifiers,{K::KW_CONST,K::KW_CHAR})||
           !cast_reference_declarator(a[1]->declarator,K::OP_STAR,false,false)||
           !expected_param_name(a[1]->declarator->name,src->name)||!search_type(src->type,SearchType::Read))return false;
        if(which==4) {
            const auto* call=access_write(ret,f,dst->entity,strings_.append);
            return call&&strings_.append!=strings_.assign&&n&&a[2]->specifiers.size==1&&unit_size_name(a[2]->specifiers[0],f->scope,n->type)&&
                same_type(n->type,decimal_.size)&&probe_name(a[2]->declarator,n,f->scope,false)&&
                access_id(call->arguments[0],src->entity)&&access_id(call->arguments[1],n->entity);
        }
        // Keep the source check on the left of the short-circuit, before
        // either the measured read or the owning assignment.
        const auto* both=expected_binary(ret,K::OP_LAND);
        if(!both||both->alternative||!access_op(both,FundamentalType::Bool)||
           !writer_id(both->left,src->entity,true)||!same_type(both->left->facts->type,src->type))return false;
        const auto* cv=both->left->facts->conversion;
        if(!cv||cv->form!=ConversionForm::Standard||cv->first!=LvalueTransform::LvalueToRvalue||
           cv->second!=ValueConversion::PointerBoolean||cv->argument||cv->constructor||cv->after||cv->ambiguous)
            return false;
        const auto* call=access_write(both->right,f,dst->entity,strings_.assign);
        if(!call||!access_id(call->arguments[0],src->entity))return false;
        const auto* length=writer_selected(call->arguments[1]);
        const auto* read=writer_call(call->arguments[1],1,length);
        if(!length||!length->is_static||!length->member||!length->owner||!length->owner->entity||
           !read||!writer_scalar(read)||!same_type(read->facts->type,decimal_.size)||
           read->callee->kind!=ExprKind::Id||read->callee->facts->entity!=length||
           !access_id(read->arguments[0],src->entity))return false;
        const auto* name=static_cast<const IdExpr*>(read->callee)->name;
        if(!plain_name(name)||name->components.size!=2||name->typename_keyword||name->global||
           name->components[0].identifier!=length->owner->entity->name||name->last().identifier!=length->name||
           length->owner->parent!=strings_.owner->owner||!string_access_edge(f,length,read))return false;
        strings_.length=length;
        return true;
    }
    const VariableEntity* access_plain(const Stmt* s,const FunctionEntity* f,bool array) {
        const auto* d=static_cast<const SimpleDecl*>(iterator_declaration(s,DeclKind::Simple));
        if(!d||s->selection_init||d->attributes||d->decomposition||d->declarators.size!=1||d->specifiers.size!=1)
            return nullptr;
        const auto& x=d->declarators[0];
        const auto* b=x.declared;
        if(!b||!b->entity||b->kind!=BindingKind::Variable||b->entity->kind!=EntityKind::Variable||x.initializer||
           !b->name||b->name!=b->entity->name||!b->declared_in||b->declared_in->kind!=ScopeKind::Block||
           !enclosing_scope(f->scope,b->declared_in)||b->entity->owner!=b->declared_in||b->hidden||b->invisible||
           b->introduced_by_using||!same_type(b->entity->type,b->type)||!automatic(b->entity))return nullptr;
        const auto* slot=graph_.names.find(b->declared_in,b->name);
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!slot||slot->value!=b||v->member||v->is_static||v->is_thread_local||v->is_extern||v->is_mutable||
           v->structured_binding||v->is_constexpr||v->alignment_request||v->c_scope_cleanup)return nullptr;
        if(array)return !v->constructor&&search_word(d->specifiers[0],TokenKind::KW_CHAR)&&
            access_bound(x.declarator,v->type,v->name,false)?v:nullptr;
        return v->constructor&&d->specifiers[0].kind==DeclSpecKind::Name&&probe_name(x.declarator,b,v->owner,false)&&
            string_fp_alias(v->owner,d->specifiers[0].name,string_fp_.alias,1)&&same_type(v->type,string_fp_.alias->type)?v:nullptr;
    }
    bool access_unsigned(const FunctionEntity* f) {
        using K=TokenKind;using F=FundamentalType;
        const auto& p=f->parameters->parameters;
        const auto* mag=f->scope->bindings;
        const auto* negative=mag->next;
        if(!access_words(p[0]->specifiers,{K::KW_UNSIGNED,K::KW_LONG,K::KW_LONG})||
           !access_words(p[1]->specifiers,{K::KW_BOOL})||!probe_name(p[0]->declarator,mag,f->scope,false)||
           !probe_name(p[1]->declarator,negative,f->scope,false)||!float_fundamental(mag->type,F::UnsignedLongLongInt)||
           !float_fundamental(negative->type,F::Bool))return false;
        const auto& s=f->body->body->items;
        const auto* digits=access_plain(s[0],f,true);
        FPLocal first{};
        if(!digits||!string_fp_local(first,s[1],f,0)||digits->owner!=first.var->owner||
           !access_words(first.decl->specifiers,{K::KW_CONST,K::KW_UNSIGNED})||first.var->type->cv!=kConst||
           !float_fundamental(first.var->type->unqualified,F::UnsignedInt))return false;
        const auto* make=writer_call(first.value,3,strings_.tail);
        if(!make||!access_owner_call(make->callee,strings_.tail,false)||!writer_scalar(make)||
           !writer_id(make->arguments[0],digits,true)||!render_value(make->arguments[0])||
           !make->arguments[0]->facts->conversion||
           !same_type(make->arguments[0]->facts->conversion->target,strings_.tail->type->params[0])||
           !access_id(make->arguments[1],mag->entity)||!access_id(make->arguments[2],negative->entity)||
           !string_access_edge(f,strings_.tail,make))return false;
        const auto* result=access_plain(s[2],f,false);
        if(!result||result->owner!=digits->owner||!result->constructor->constructor||
           result->constructor->owner!=ClassOf(result->type)->scope||result->constructor->type->param_count||
           !string_access_edge(f,result->constructor,nullptr))return false;
        strings_.init=result->constructor;
        const auto* branch=emit_branch(s[3]);
        const auto* failed=branch?writer_unary(branch->condition.expression,K::OP_LNOT):nullptr;
        if(!failed||!access_op(failed,F::Bool)||!writer_scalar(failed))return false;
        const auto* call=access_write(failed->operand,f,result,strings_.assign);
        if(!call)return false;
        const auto* pos=expected_binary(call->arguments[0],K::OP_PLUS);
        const auto* len=expected_binary(call->arguments[1],K::OP_MINUS);
        if(!pos||pos->alternative||!pos->facts||pos->facts->entity||pos->facts->flags||
           !search_type(pos->facts->type,SearchType::Mutable)||!writer_id(pos->left,digits,true)||
           !writer_scalar(pos->left,LvalueTransform::ArrayToPointer)||!access_id(pos->right,first.var)||
           !len||len->alternative||!access_op(len,F::UnsignedInt)||!access_const(len->left,"21",F::Int)||
           !access_id(len->right,first.var)||!len->facts->conversion||
           !same_type(len->facts->conversion->target,decimal_.size))return false;
        const auto* terminate=search_expr(branch->then_branch);
        const auto* fail=writer_selected(terminate);
        const auto* stop=writer_call(terminate,0,fail);
        if(!fail||!fail->noreturn||!stop||!access_owner_call(stop->callee,fail,true)||
           !string_access_edge(f,fail,stop)||!string_fp_move(inert_return(s[4]),result)||
           !string_access_edge(f,string_fp_.move,nullptr))return false;
        strings_.fail=fail;
        return true;
    }
    bool access_signed(const FunctionEntity* f) {
        using K=TokenKind;using F=FundamentalType;
        const auto* p=f->parameters->parameters[0];
        const auto* v=f->scope->bindings;
        if(!access_words(p->specifiers,{K::KW_LONG,K::KW_LONG})||!probe_name(p->declarator,v,f->scope,false)||
           !float_fundamental(v->type,F::LongLongInt))return false;
        const auto& s=f->body->body->items;
        FPLocal negative{},bits{};
        if(!string_fp_local(negative,s[0],f,0)||!string_fp_local(bits,s[1],f,0)||
           negative.var->owner!=bits.var->owner||negative.var->type->cv!=kConst||bits.var->type->cv!=kConst||
           !float_fundamental(negative.var->type->unqualified,F::Bool)||
           !float_fundamental(bits.var->type->unqualified,F::UnsignedLongLongInt)||
           !access_words(negative.decl->specifiers,{K::KW_CONST,K::KW_BOOL})||
           !access_words(bits.decl->specifiers,{K::KW_CONST,K::KW_AUTO}))return false;
        const auto* test=expected_binary(negative.value,K::OP_LT);
        if(!test||test->alternative||!access_op(test,F::Bool)||!access_id(test->left,v->entity)||
           !access_const(test->right,"0",F::Int)||bits.value->kind!=ExprKind::Cast||
           !render_value(bits.value)||!writer_scalar(bits.value))return false;
        const auto& cast=static_cast<const CastExpr&>(*bits.value);
        if(cast.cast!=K::KW_STATIC_CAST||!bit_unsigned(cast.type,4)||
           !access_id(cast.operand,v->entity,ValueConversion::IntegralConversion))return false;
        const auto* dest=strings_.methods[0];
        const auto* call=writer_call(inert_return(s[2]),2,dest);
        if(!call||!access_owner_call(call->callee,dest,false)||!writer_scalar(call)||
           !access_id(call->arguments[1],negative.var)||call->arguments[0]->kind!=ExprKind::Conditional||
           !access_op(call->arguments[0],F::UnsignedLongLongInt))return false;
        // Negate after the unsigned conversion, including LLONG_MIN.
        const auto& split=static_cast<const ConditionalExpr&>(*call->arguments[0]);
        const auto* neg=expected_binary(split.then_expr,K::OP_MINUS);
        return access_id(split.condition,negative.var)&&neg&&!neg->alternative&&access_op(neg,F::UnsignedLongLongInt)&&
            access_const(neg->left,"0ULL",F::UnsignedLongLongInt)&&access_id(neg->right,bits.var)&&
            access_id(split.else_expr,bits.var)&&string_access_edge(f,dest,call);
    }
    bool access_pattern(const TemplateDecl& t,const ClassEntity* owner) {
        if(!t.declaration||t.declaration->kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        if(!d.declared||d.specifiers.size!=2||d.specifiers[1].kind!=DeclSpecKind::Name)return false;
        const auto* primary=function(d.declared);
        const auto* n=d.specifiers[1].name;
        if(!primary||!plain_name(n)||n->components.size!=2)return false;
        const auto* api=invoke_namespace(graph_.global,n->components[0]);
        const auto* slot=api?graph_.names.find(api,n->last().identifier):nullptr;
        const auto* alias=slot?slot->type:nullptr;
        if(!alias||alias->kind!=BindingKind::TypeAlias||!binding_identity(alias)||!checked_type(alias->type)||
           alias->type->kind!=TypeKind::Class||alias->type->cv)return false;
        const auto* c=ClassOf(alias->type);
        const auto* uses=analyzer_.native_function_uses();
        if(!c||!c->scope||!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        // Resolve candidates from actual selected calls. Each of the
        // three instantiations must later use these exact declarations,
        // also checked against the owner's independently proven roles.
        const FunctionEntity *counted=nullptr,*data=nullptr;
        for(const auto& edge:*uses) {
            if(!edge.caller||edge.caller->primary!=primary)continue;
            const auto* f=edge.target;
            if(!f||!edge.call||!checked_type(f->type))return false;
            if(f->owner!=c->scope)continue;
            if(f->constructor&&f->type->param_count!=3)continue;
            auto& role=f->constructor?counted:data;
            if(role&&role!=f)return false;
            role=f;
        }
        return string_fp_primary(t,owner,alias,counted,data);
    }
    bool access_helper(const Decl* decl,unsigned i) {
        using K=TokenKind;
        if(!decl||decl->kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(*decl);
        const auto* f=d.declared?function(d.declared):nullptr;
        const auto* scope=strings_.owner->scope;
        if(!f||d.declared->access!=Access::Public||
           !access_signature(d,f,scope,i==1?1:i==4?3:2,true,i>=2)||d.specifiers.size!=2||
           !search_word(d.specifiers[0],K::KW_STATIC)||f->body->body->items.size!=(i==0?5u:i==1?3u:1u))return false;
        if(i<2) {
            if(d.specifiers[1].kind!=DeclSpecKind::Name||
               !string_fp_alias(scope,d.specifiers[1].name,string_fp_.alias,1)||
               !same_type(f->type->element,string_fp_.alias->type))return false;
        }else if(!search_word(d.specifiers[1],K::KW_BOOL)||!search_type(f->type->element,SearchType::Bool))
            return false;
        if(i==0?!access_unsigned(f):i==1?!access_signed(f):!access_copy(f,i))return false;
        strings_.methods[i]=f;
        return true;
    }
    bool string_access_decl(const ClassDecl& d,const Scope* scope) {
        using K=TokenKind;
        if(!strings_.tail||strings_.tail->owner!=scope||strings_.definition)return false;
        const auto& s=d.specifier;
        if(s.kind==DeclSpecKind::Elaborated) {
            if(strings_.owner||s.keyword!=K::KW_STRUCT||!plain_name(s.name)||s.name->qualified()||
               s.name->typename_keyword)return false;
            const auto* slot=graph_.names.find(scope,s.name->last().identifier);
            const auto* b=slot?slot->tag:nullptr;
            if(!b||slot->type!=b||slot->value||!b->entity||b->kind!=BindingKind::Type||
               b->entity->kind!=EntityKind::Class||!binding_identity(b)||b->declared_in!=scope||
               b->hidden||b->invisible||b->introduced_by_using)return false;
            const auto* c=static_cast<const ClassEntity*>(b->entity);
            if(c->owner!=scope||c->name!=b->name||c->templ||!c->scope||c->scope->directives||
               !c->complete||c->dynamic||c->polymorphic||c->storage||c->inherits_constructors||
               c->contains_volatile_or_union||c->dependent_bases||c->bases||c->base_count||c->member_count||
               c->alignment_request||c->pack||c->packed||c->may_alias||!checked_type(c->type)||
               c->type->kind!=TypeKind::Class||c->type->cv||ClassOf(c->type)!=c||c->members||
               c->user_declared_constructor||c->declared_copy_kinds)return false;
            strings_.owner=c;
            return true;
        }
        const auto* w=s.kind==DeclSpecKind::Class?s.class_specifier:nullptr;
        const auto* c=strings_.owner;
        if(!c||!w||w->key!=K::KW_STRUCT||!expected_param_name(w->name,c->name)||w->members.size!=6||
           w->attributes||w->storage||w->final||w->pack||w->has_base_clause||!w->bases.empty()||
           !w->members[2]||w->members[2]->kind!=DeclKind::Template||
           !access_pattern(static_cast<const TemplateDecl&>(*w->members[2]),c))return false;
        for(unsigned i=0;i<5;++i)if(!access_helper(w->members[i+(i>=2)],i))return false;
        strings_.definition=true;
        return true;
    }
    bool string_access_root(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        using K=TokenKind;using F=FundamentalType;
        if(!strings_.tail)return access_tail(d,f,owner);
        if(!strings_.definition||!f||f->owner!=owner||owner!=string_fp_.alias->declared_in||
           f->primary||f->instantiated||f->templated||f->odr_use_observations||f->definition_demanded||
           f->demand_node||f->demands||f->last_demand||!explicit_abi_supported(f)||!binding_identity(d.declared)||
           !string_fp_signature(d,f,string_fp_.alias,false)||f->scope->parent!=owner||
           f->body->body->items.size!=1)return false;
        const auto* t=f->type->params[0];
        const F kinds[]={F::Int,F::UnsignedInt,F::LongInt,F::UnsignedLongInt,F::LongLongInt,F::UnsignedLongLongInt};
        unsigned i=0;
        while(i<6&&!float_fundamental(t,kinds[i]))++i;
        if(i==6||strings_.roots[i])return false;
        const bool sign=i%2==0;
        const auto& spec=f->parameters->parameters[0]->specifiers;
        if(spec.size!=(sign?1u:2u)+unsigned(i>=4)||(!sign&&!search_word(spec[0],K::KW_UNSIGNED))||
           !search_word(spec[!sign],i<2?K::KW_INT:K::KW_LONG)||(i>=4&&!search_word(spec[unsigned(!sign)+1],K::KW_LONG)))
            return false;
        const auto* target=strings_.methods[sign?1:0];
        const auto* call=writer_call(inert_return(f->body->body->items[0]),sign?1:2,target);
        if(!string_fp_call(call,target,f->scope,false,false)||
           !access_id(call->arguments[0],f->scope->bindings->entity,
                      i<4?ValueConversion::IntegralConversion:ValueConversion::None)||
           !same_type(call->arguments[0]->facts->conversion->result,target->type->params[0]))return false;
        if(!sign&&(!emit_keyword(call->arguments[1],K::KW_FALSE)||!writer_scalar(call->arguments[1])||
                   !search_type(call->arguments[1]->facts->type,SearchType::Bool)))return false;
        if(!string_access_edge(f,target,call))return false;
        strings_.roots[i]=f;
        return true;
    }
    bool string_access_audit() {
        const auto* uses=analyzer_.native_function_uses();
        const auto* tail=strings_.tail;
        if(!tail||!uses||uses->size()>budget_||strings_.finished)return false;
        budget_-=uses->size();
        ViewSet roots,helpers,expected;
        if(strings_.owner) {
            if(!strings_.definition||!string_fp_.audited||strings_.edges.size()!=16)return false;
            for(const auto* f:strings_.roots)
                if(!f||f->name!=string_fp_.roots[0]->name||!roots.insert(f).second)return false;
            for(const auto* f:strings_.methods) {
                if(!f||!helpers.insert(f).second)return false;
                ViewSet targets;
                for(const auto& edge:strings_.edges)if(edge.caller==f)targets.insert(edge.target);
                if(!view_demand_list(f->demands,targets,false))return false;
            }
            expected.insert(strings_.methods[0]);
            expected.insert(strings_.methods[1]);
        }else if(!strings_.edges.empty()||strings_.definition)return false;
        helpers.insert(tail);
        for(const auto* f:helpers) {
            const auto incoming=string_access_calls(f);
            if(incoming!=f->odr_use_observations||bool(f->demand_node)!=bool(incoming)||
               (f->demand_node&&(!f->demand_node->call||f->demand_node->function!=f)))return false;
        }
        for(const auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function||roots.contains(n->function))return false;
            if(helpers.contains(n->function)&&(!n->call||!expected.erase(n->function)))return false;
        }
        if(!expected.empty())return false;
        auto pending=strings_.edges;
        const auto own=[&](const FunctionEntity* f) {
            return f&&(roots.contains(f)||helpers.contains(f)||(strings_.owner&&f->owner==strings_.owner->scope));
        };
        for(const auto& edge:*uses) {
            if(!own(edge.caller)&&!own(edge.target))continue;
            if(string_fp_observed(edge))continue;
            bool hit=false;
            for(auto& known:pending) {
                if(!step(UINT32_MAX))return false;
                if(!render_same(known,edge))continue;
                known=pending.back();pending.pop_back();hit=true;break;
            }
            if(!hit)return false;
        }
        return pending.empty();
    }
    bool string_access_finish() {
        if(!strings_.tail)return !strings_.owner&&!strings_.definition;
        if(!string_access_audit())return false;
        if(strings_.owner) {
            if(!string_access_dependencies(strings_.storage,strings_.init,strings_.assign,strings_.assign_from,
                                           strings_.append,strings_.fail,strings_.length))return false;
            for(const auto* f:strings_.roots)out_.dormant_decimal_methods.push_back(f);
            for(const auto* f:strings_.methods)out_.dormant_decimal_methods.push_back(f);
        }
        out_.dormant_decimal_methods.push_back(strings_.tail);
        strings_.finished=true;
        return true;
    }

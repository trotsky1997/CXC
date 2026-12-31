// SPDX-License-Identifier: Apache-2.0
// A closed family of three bit readers and five predicates per format.
// Only independently checked, non-emitted functions can participate.
// This is not a general proof of representation or pointer casts.
    struct FloatPredicates {
        const Scope* detail=nullptr;
        const Binding* words[2]{};
        const ClassEntity* extended=nullptr;
        const VariableEntity* fields[2]{};
        const FunctionEntity* copy=nullptr;
        const FunctionEntity* functions[18]{};
        const Expr* calls[17]{};
        unsigned count=0;
    } floats_;
    static bool float_fundamental(const Type* t,FundamentalType kind) {
        return t&&t->kind==TypeKind::Fundamental&&!t->cv&&t->fundamental==kind&&
            t->target==target_model::Target::Linux;
    }
    const Binding* float_word(const Scope* owner,const Expr* e,bool wide) {
        using K=TokenKind;using F=FundamentalType;
        const auto* eq=expected_binary(bare(e),K::OP_EQ);
        if(!eq||!eq->left||eq->left->kind!=ExprKind::Sizeof||!eq->left->facts||
           !expected_literal(eq->right,wide?"8":"4")||eq->left->facts->value!=(wide?8u:4u)||
           !wide_unsigned(eq->left->facts->type)||!plain_prvalue(eq->left))return nullptr;
        const auto& x=static_cast<const SizeofExpr&>(*eq->left);
        const auto* n=transform_name(x.type);
        if(x.operand||!n||!plain_name(n)||n->qualified())return nullptr;
        const auto* slot=graph_.names.find(owner,n->last().identifier);
        const auto* b=slot?slot->type:nullptr;
        uint64_t size=0,align=0;
        if(!b||slot->value||slot->functions||b->kind!=BindingKind::TypeAlias||b->introduced_by_using||
           b->hidden||b->invisible||b->aligned_alias||b->declared_in!=owner||b->name!=n->last().identifier||
           !binding_identity(b)||!b->entity||b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner||
           b->entity->name!=b->name||!same_type(b->type,b->entity->type)||
           !float_fundamental(b->type,wide?F::UnsignedLongInt:F::UnsignedInt)||
           !analyzer_.object_layout(b->type,size,align)||size!=eq->left->facts->value||size!=align)return nullptr;
        return b;
    }
    bool float_assertion(const StaticAssertDecl& d,const Scope* owner) {
        if(floats_.detail||!tag_mode(owner)||!owner->parent||!owner->parent->parent||
           owner->parent->parent->parent!=graph_.global||owner->directives||!d.condition||
           d.user_defined_message||d.has_message||!step(d.location))return false;
        const auto* both=expected_binary(d.condition,TokenKind::OP_LAND);
        if(!both)return false;
        const auto* narrow=float_word(owner,both->left,false);
        const auto* wide=float_word(owner,both->right,true);
        if(!narrow||!wide)return false;
        floats_.detail=owner;
        floats_.words[0]=narrow;
        floats_.words[1]=wide;
        ++out_.constant_value_checks;
        return true;
    }
    bool float_field(const Decl* d,const ClassEntity* c,const DataMember* m,unsigned i) {
        using K=TokenKind;
        if(!d||d->kind!=DeclKind::Simple||!m||m->packed||m->overlapping||m->bit_field||m->ordinal!=i||
           m->offset!=i*64u||m->access!=Access::Public)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(decl.attributes||decl.decomposition||decl.declarators.size!=1||decl.specifiers.size!=1+i)return false;
        const auto& item=decl.declarators[0];
        const auto* b=item.declared;
        if(!b||!b->entity||b->kind!=BindingKind::Variable||b->entity->kind!=EntityKind::Variable||
           !b->name||b->entity->name!=b->name||b->entity->owner!=c->scope||b->declared_in!=c->scope||
           item.initializer||b->access!=Access::Public||b->hidden||b->invisible||b->introduced_by_using||
           !binding_identity(b)||!probe_name(item.declarator,b,c->scope,false)||b->entity!=m->variable||
           !checked_type(b->type)||!same_type(b->type,b->entity->type))return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!v->member||v->data_member!=m||v->alignment_request||v->is_static||v->bit_field||v->is_mutable||
           v->is_thread_local||v->is_extern||v->is_constexpr||v->is_constinit||v->constructor)return false;
        const auto* word=floats_.words[1];
        if(i) {
            if(!search_word(decl.specifiers[0],K::KW_UNSIGNED)||!search_word(decl.specifiers[1],K::KW_SHORT)||
               !float_fundamental(b->type,FundamentalType::UnsignedShortInt))return false;
        }else if(!view_named(decl.specifiers[0],word->name)||!same_type(b->type,word->type))return false;
        floats_.fields[i]=v;
        return true;
    }
    bool float_record(const ClassDecl& d,const Scope* owner) {
        if(!floats_.detail||floats_.detail!=owner||floats_.count!=2||floats_.extended)return false;
        const auto* w=d.specifier.kind==DeclSpecKind::Class?d.specifier.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||!plain_name(w->name)||w->name->qualified()||w->members.size!=2||
           w->attributes||w->storage||w->final||w->pack||w->has_base_clause||!w->bases.empty())return false;
        const auto* slot=graph_.names.find(owner,w->name->last().identifier);
        const auto* b=slot?slot->tag:nullptr;
        if(!b||slot->type!=b||slot->value||!b->entity||b->kind!=BindingKind::Type||
           b->entity->kind!=EntityKind::Class||!binding_identity(b)||b->declared_in!=owner||
           b->hidden||b->invisible||b->introduced_by_using)return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        uint64_t size=0,align=0;
        if(c->owner!=owner||c->name!=b->name||c->templ||!c->scope||c->scope->directives||
           !c->complete||c->dynamic||c->polymorphic||c->storage||c->inherits_constructors||
           c->contains_volatile_or_union||c->dependent_bases||c->bases||c->base_count||c->member_count!=2||
           c->alignment_request||c->pack||c->packed||c->may_alias||!checked_type(c->type)||
           c->type->kind!=TypeKind::Class||c->type->cv||ClassOf(c->type)!=c||!c->members||
           !c->members->next||c->members->next->next||c->user_declared_constructor||c->declared_copy_kinds||
           !analyzer_.object_layout(c->type,size,align)||size!=16||align!=8||
           !float_field(w->members[0],c,c->members,0)||!float_field(w->members[1],c,c->members->next,1))return false;
        floats_.extended=c;
        out_.lookup_identity_checks+=3;
        return true;
    }
    struct FloatBody {
        const FunctionEntity* fn;
        const Entity* value;
        unsigned format;
        unsigned role;
    };
    bool float_header(FloatBody& frame,const FunctionDecl& d,const Scope* owner) {
        using K=TokenKind;using F=FundamentalType;
        const auto* f=frame.fn;
        const auto* b=d.declared;
        const bool simple=frame.role==0;
        const bool extended=frame.format==2;
        const bool local=simple&&extended;
        if(!byte_definition(d,f)||!b||f->owner!=owner||f->member||f->c_linkage||f->inline_member==local||
           f->internal_linkage!=local||f->is_constexpr==local||f->is_operator||f->used||f->definition_demanded||
           f->primary||f->contracts||f->constraint_predicate||f->default_arguments||f->defaulted||f->denotes||
           f->always_inline||f->gnu_inline||f->naked||f->noreturn||f->unavailable||f->overloadable||
           f->definition_location!=d.location+1||!isolated_at(owner,f->definition_ordinal)||
           !f->name||f->scope->parent!=owner||f->scope->directives||b->kind!=BindingKind::Function||
           b->declared_in!=owner||b->introduced_by_using||b->hidden||b->invisible||b->entity!=f||
           f->name!=b->name||graph_.asm_label(f)||graph_.symbol_attributes(f)||
           !probe_name(d.declarator,b,owner,true))return false;
        const auto& clause=d.declarator->suffixes[0];
        if(clause.kind!=DeclaratorSuffixKind::Function||clause.parameters!=f->parameters||
           clause.qualifiers.size!=1||clause.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||
           clause.qualifiers[0].has_operand||clause.qualifiers[0].noexcept_operand||RequiresClause(&clause)||
           f->type->param_count!=1||f->parameters->has_defaults||d.specifiers.size!=2u+local||
           !search_word(d.specifiers[0],local?K::KW_STATIC:K::KW_CONSTEXPR)||
           (local&&!search_word(d.specifiers[1],K::KW_INLINE)))return false;
        const auto& result=d.specifiers[1+unsigned(local)];
        if(simple) {
            const auto* type=extended?floats_.extended->type:floats_.words[frame.format]->type;
            const auto* name=extended?floats_.extended->name:floats_.words[frame.format]->name;
            if(!view_named(result,name)||!same_type(f->type->element,type))return false;
        }else if(!search_word(result,K::KW_BOOL)||!search_type(f->type->element,SearchType::Bool))return false;
        const auto* v=f->scope->bindings;
        const auto* param=f->parameters->parameters[0];
        if(!v||v->next||!v->name||!exchange_parameter(f->scope,v,v->name,f->type->params[0])||
           !probe_name(param->declarator,v,f->scope,false)||param->specifiers.size!=1u+extended||
           (extended&&!search_word(param->specifiers[0],K::KW_LONG))||
           !search_word(param->specifiers[extended],frame.format?K::KW_DOUBLE:K::KW_FLOAT)||
           !float_fundamental(v->type,extended?F::LongDouble:frame.format?F::Double:F::Float))return false;
        uint64_t size=0,align=0;
        if(!analyzer_.object_layout(v->type,size,align)||size!=(4u<<frame.format)||align!=size)return false;
        const auto* o=graph_.names.find(owner,b->name);
        unsigned seen=0;
        for(const auto* node=o?o->functions:nullptr;node;node=node->next) {
            if(!step(d.location)||!node->binding||!function(node->binding))return false;
            seen+=unsigned(node->binding==b);
        }
        if(seen!=1)return false;
        frame.value=v->entity;
        return true;
    }
    bool float_cast(const FloatBody& frame,const Expr* e) {
        const auto* b=floats_.words[frame.format];
        if(!bit_builtin(e,b->name,frame.value->name)||!e->facts||e->facts->flags||
           e->facts->category!=ValueCategory::PRValue||!same_type(e->facts->type,b->type))return false;
        const auto& x=static_cast<const BuiltinTraitExpr&>(*e);
        return writer_id(x.operand,frame.value,true)&&element_lookup(frame.fn->scope,b->declared_in,b->name,e->location);
    }
    bool float_address(const Expr* e,const Entity* variable,const VariableEntity* field=nullptr) {
        if(!e||e->kind!=ExprKind::Unary||!e->facts||e->facts->flags||e->facts->category!=ValueCategory::PRValue||
           !checked_type(e->facts->type)||e->facts->type->kind!=TypeKind::Pointer||
           !same_type(e->facts->type->element,field?field->type:variable->type))return false;
        const auto& x=static_cast<const UnaryExpr&>(*e);
        if(x.op!=TokenKind::OP_AMP||x.alternative||!x.operand)return false;
        if(!field)return writer_id(x.operand,variable,true);
        if(x.operand->kind!=ExprKind::Member||!x.operand->facts||x.operand->facts->entity!=field||
           x.operand->facts->category!=ValueCategory::LValue||!same_type(x.operand->facts->type,field->type))
            return false;
        const auto& m=static_cast<const MemberExpr&>(*x.operand);
        return m.op==TokenKind::OP_DOT&&expected_param_name(m.member,field->name)&&writer_id(m.base,variable,true);
    }
    bool float_copy(const Stmt* s,const Entity* result,const Entity* raw,unsigned i) {
        const auto* e=bit_stmt(s);
        const auto* target=writer_selected(e);
        const auto* call=writer_call(e,3,target);
        if(!target||!call||target->owner!=graph_.global||target->defined||target->member||
           !target->c_linkage||target->definition_demanded||!target->nothrow||target->used||target->templated||
           target->instantiated||!target->name||graph_.asm_label(target)||graph_.symbol_attributes(target)||
           !explicit_abi_supported(target)||!checked_type(target->type)||target->type->kind!=TypeKind::Function||
           !target->type->params||target->type->param_count!=3||target->type->variadic||
           (i&&target!=floats_.copy)||call->callee->facts->entity!=target)return false;
        // This external ABI name is part of the operation. An overload
        // with the same types, including memmove, is a different call.
        if(std::string_view(target->name->spelling,target->name->length)!="memcpy")return false;
        const auto* t=target->type;
        if(!service_void_pointer(t->element,0)||!same_type(t->params[0],t->element)||
           !service_void_pointer(t->params[1],kConst)||!wide_unsigned(t->params[2]))return false;
        const auto* n=expected_id(call->callee);
        if(!searches_.owner||!element_namespace(raw->owner,n,searches_.owner,1)||
           !invoke_component(n->last(),0)||n->last().identifier!=target->name)return false;
        const auto& args=call->arguments;
        if(!float_address(args[0],result,floats_.fields[i])||!expected_literal(args[2],i?"2":"8"))return false;
        const auto* ptr=args[1];
        if(i) {
            const auto* offset=expected_binary(ptr,TokenKind::OP_PLUS);
            if(!offset||!expected_literal(offset->right,"8"))return false;
            ptr=offset->left;
        }
        for(unsigned j=0;j<3;++j) {
            const auto* facts=args[j]?args[j]->facts:nullptr;
            const auto* c=facts?facts->conversion:nullptr;
            if(!c||c->form!=ConversionForm::Standard||!same_type(c->result,t->params[j])||
               c->argument||c->after||c->constructor||c->ambiguous||facts->flags)return false;
        }
        if(!writer_id(ptr,raw,true)||!same_type(args[1]->facts->type,raw->type))return false;
        floats_.copy=target;
        floats_.calls[15+i]=e;
        return true;
    }
    bool float_raw(const Entity* raw,const Expr* e,const Entity* value) {
        using K=TokenKind;
        if(!e||e->kind!=ExprKind::Cast||!expansion_value(e,true)||!same_type(e->facts->type,raw->type)||
           raw->type->kind!=TypeKind::Pointer||raw->type->cv||!raw->type->element||raw->type->element->cv!=kConst||
           !float_fundamental(raw->type->element->unqualified,FundamentalType::UnsignedChar))return false;
        const auto& cast=static_cast<const CastExpr&>(*e);
        const auto* t=cast.type;
        return cast.cast==K::KW_REINTERPET_CAST&&t&&t->specifiers.size==3&&
            search_word(t->specifiers[0],K::KW_CONST)&&search_word(t->specifiers[1],K::KW_UNSIGNED)&&
            search_word(t->specifiers[2],K::KW_CHAR)&&
            cast_reference_declarator(t->declarator,K::OP_STAR,true,false)&&
            float_address(cast.operand,value);
    }
    const VariableEntity* float_local(const FloatBody& frame,const Stmt* s,const Expr*& init,bool raw,bool record) {
        using K=TokenKind;
        const auto* decl=slot_declaration(s);
        if(!decl||decl->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        if(d.attributes||d.decomposition||d.declarators.size!=1||d.specifiers.size!=(record?1u:2u))return nullptr;
        const auto& x=d.declarators[0];
        const auto* b=x.declared;
        const auto* scope=b?b->declared_in:nullptr;
        const auto* slot=scope&&b->name?graph_.names.find(scope,b->name):nullptr;
        if(!slot||slot->value!=b||slot->type||scope->kind!=ScopeKind::Block||scope->directives||
           !enclosing_scope(frame.fn->scope,scope)||b->kind!=BindingKind::Variable||!b->entity||
           b->entity->kind!=EntityKind::Variable||b->entity->owner!=scope||b->entity->name!=b->name||
           !automatic(b->entity)||!same_type(b->type,b->entity->type)||!checked_type(b->type))return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* a=x.initializer;
        if(v->alignment_request||v->is_constexpr||v->constructor||v->asm_gpr||graph_.asm_label(v)||
           graph_.symbol_attributes(v)||!a||!a->arguments.empty()||a->array_copy||!(init=a->expression))return nullptr;
        if(raw) {
            if(!cast_reference_declarator(x.declarator,K::OP_STAR,false,false)||
               !expected_param_name(x.declarator->name,b->name))return nullptr;
        }else if(!probe_name(x.declarator,b,scope,false))return nullptr;
        if(record) {
            const auto* c=floats_.extended;
            if(!c||!view_named(d.specifiers[0],c->name)||!same_type(c->type,v->type)||
               a->kind!=InitializerKind::Braced||init->kind!=ExprKind::BracedInit||!init->facts||
               !same_type(init->facts->type,c->type)||init->facts->flags||
               !static_cast<const BracedInitList*>(init)->elements.empty())return nullptr;
        }else if(a->kind!=InitializerKind::Assign||!search_word(d.specifiers[0],K::KW_CONST)||
                 !search_word(d.specifiers[1],K::KW_AUTO))return nullptr;
        return v;
    }
    bool float_extended_reader(const FloatBody& frame,const CompoundItems& body) {
        if(body.size!=5)return false;
        const Expr* init=nullptr;
        const auto* result=float_local(frame,body[0],init,false,true);
        const auto* raw=float_local(frame,body[1],init,true,false);
        if(!result||!raw||result==raw||result->owner!=raw->owner||!float_raw(raw,init,frame.value)||
           !float_copy(body[2],result,raw,0)||!float_copy(body[3],result,raw,1))return false;
        const auto* ret=inert_return(body[4]);
        if(!ret||!unqualified_id(ret,result->name)||!ret->facts||ret->facts->entity!=result||ret->facts->flags||
           !same_type(ret->facts->type,result->type)||ret->facts->category!=ValueCategory::XValue)return false;
        const auto* conv=ret->facts->conversion;
        return conv&&conv->form==ConversionForm::Standard&&same_type(conv->result,result->type)&&!conv->ambiguous;
    }
    bool float_function(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        if(!floats_.detail||floats_.count>=18||!f||!owner||!owner->entity)return false;
        const unsigned i=floats_.count;
        const bool simple=i<3;
        FloatBody frame{f,nullptr,simple?i:(i-3)/5,simple?0u:1+(i-3)%5};
        if((simple?owner!=floats_.detail:owner!=searches_.owner)||
           (i>=2&&!floats_.extended)||!float_header(frame,d,owner))return false;
        const auto& body=f->body->body->items;
        if(simple) {
            if(i&&f->name!=floats_.functions[0]->name)return false;
            if(i<2?(body.size!=1||!float_cast(frame,inert_return(body[0]))):!float_extended_reader(frame,body))
                return false;
        }else {
            if(i>=8&&f->name!=floats_.functions[3+(i-3)%5]->name)return false;
            if(frame.format<2?!float_binary_predicate(frame,body):!float_extended_predicate(frame,body))return false;
        }
        floats_.functions[i]=f;
        ++floats_.count;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool float_read(const FloatBody& frame,const Expr* e) {
        const auto* fn=floats_.functions[frame.format];
        const auto* call=writer_call(e,1,fn);
        if(!fn||!call||call->callee->facts->entity!=fn||!same_type(e->facts->type,fn->type->element)||
           !writer_id(call->arguments[0],frame.value,true))return false;
        const auto* n=expected_id(call->callee);
        if(!element_namespace(frame.fn->scope,n,floats_.detail,3)||
           !invoke_component(n->last(),0)||n->last().identifier!=fn->name)return false;
        const auto* conversion=call->arguments[0]->facts->conversion;
        if(!conversion||conversion->form!=ConversionForm::Standard||conversion->constructor||conversion->argument||
           conversion->after||conversion->ambiguous||conversion->first!=LvalueTransform::LvalueToRvalue||
           conversion->second!=ValueConversion::None||!same_type(conversion->result,frame.value->type))return false;
        auto& slot=floats_.calls[floats_.count-3];
        if(slot)return false;
        slot=e;
        return true;
    }
    enum class FloatMask { Sign, Infinity, Normal, Zero };
    bool float_mask(const FloatBody& frame,const Expr* e,FloatMask mask) {
        if(!e||e->kind!=ExprKind::FunctionalCast||!expansion_value(e,true)||frame.format>=2)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
        const auto* word=floats_.words[frame.format];
        if(cast.compound_type||cast.compound_storage||cast.list()||cast.arguments.size!=1||cast.type.size!=1||
           cast.type[0].kind!=DeclSpecKind::Name||!same_type(e->facts->type,word->type))return false;
        const auto* n=cast.type[0].name;
        if(!element_namespace(frame.fn->scope,n,floats_.detail,3)||
           !invoke_component(n->last(),0)||n->last().identifier!=word->name)return false;
        static const char* const tokens[2][4]={
            {"0x80000000u","0x7f800000u","0x00800000u","0"},
            {"0x8000000000000000ul","0x7ff0000000000000ul","0x0010000000000000ul","0"}};
        static const uint64_t values[2][4]={
            {0x80000000u,0x7f800000u,0x00800000u,0},
            {0x8000000000000000ull,0x7ff0000000000000ull,0x0010000000000000ull,0}};
        const auto* x=cast.arguments[0];
        return expected_literal(x,tokens[frame.format][unsigned(mask)])&&x->facts&&
            x->facts->value==values[frame.format][unsigned(mask)]&&
            (mask==FloatMask::Zero?int32(x->facts->type):same_type(x->facts->type,word->type));
    }
    bool float_masked(const FloatBody& frame,const Expr* e) {
        using K=TokenKind;
        const auto* op=expected_binary(bare(e),K::OP_AMP);
        if(!op||!expansion_value(op,true)||!same_type(op->facts->type,floats_.words[frame.format]->type)||
           !float_read(frame,op->left)||!op->right)return false;
        if(frame.role==5)return float_mask(frame,op->right,FloatMask::Sign);
        if(op->right->kind!=ExprKind::Unary||!expansion_value(op->right,true))return false;
        const auto& complement=static_cast<const UnaryExpr&>(*op->right);
        if(complement.op!=K::OP_COMPL||complement.alternative||
           !float_mask(frame,complement.operand,FloatMask::Sign))return false;
        return true;
    }
    bool float_binary_predicate(const FloatBody& frame,const CompoundItems& body) {
        using K=TokenKind;
        const auto role=frame.role;
        if(body.size!=(role==4?2u:1u))return false;
        const auto* result=inert_return(body[body.size-1]);
        if(!expansion_value(result,true)||!search_type(result->facts->type,SearchType::Bool))return false;
        if(role==4) {
            const Expr* init=nullptr;
            const auto* m=float_local(frame,body[0],init,false,false);
            const auto* both=expected_binary(result,K::OP_LAND);
            const auto* lower=both?expected_binary(both->left,K::OP_GE):nullptr;
            const auto* upper=both?expected_binary(both->right,K::OP_LT):nullptr;
            if(!m||m->type->cv!=kConst||!same_type(m->type->unqualified,floats_.words[frame.format]->type)||
               !float_masked(frame,init)||!lower||!upper||!expansion_value(lower,true)||!expansion_value(upper,true)||
               !writer_id(lower->left,m,true)||!writer_id(upper->left,m,true)||
               !float_mask(frame,lower->right,FloatMask::Normal)||!float_mask(frame,upper->right,FloatMask::Infinity))
                return false;
            return true;
        }
        const auto* test=expected_binary(result,role==1?K::OP_GT:role==2?K::OP_EQ:role==3?K::OP_LT:K::OP_NE);
        if(!test||!float_masked(frame,test->left)||
           !float_mask(frame,test->right,role==5?FloatMask::Zero:FloatMask::Infinity))return false;
        return true;
    }

    bool float_consteval(const FloatBody& frame,const Stmt* s) {
        const auto* block=expansion_block(s,1);
        const auto* test=block?expected_binary(inert_return((*block)[0]),TokenKind::OP_NE):nullptr;
        if(!test||!expansion_value(test,true)||!expected_literal(test->right,"0")||
           !test->left||test->left->kind!=ExprKind::Call||!test->left->facts)return false;
        const auto& call=static_cast<const CallExpr&>(*test->left);
        const auto* facts=call.facts;
        static const Intrinsic kinds[]={Intrinsic::IsNan,Intrinsic::IsInf,Intrinsic::IsFinite,
                                        Intrinsic::IsNormal,Intrinsic::SignBit};
        static const char* const builtins[]={"__builtin_isnan","__builtin_isinf","__builtin_isfinite",
                                             "__builtin_isnormal","__builtin_signbit"};
        const auto* n=expected_id(call.callee);
        if(!n||!plain_name(n)||n->qualified()||!n->last().identifier||
           std::string_view(n->last().identifier->spelling,n->last().identifier->length)!=builtins[frame.role-1]||
           facts->flags!=kIntrinsic||facts->value!=uint64_t(kinds[frame.role-1])||
           !int32(facts->type)||facts->entity||facts->category!=ValueCategory::PRValue||
           call.arguments.size!=1||!writer_id(call.arguments[0],frame.value,true))return false;
        const auto* c=call.arguments[0]->facts->conversion;
        return c&&c->form==ConversionForm::Standard&&!c->constructor&&!c->argument&&!c->after&&!c->ambiguous&&
            c->first==LvalueTransform::LvalueToRvalue&&c->second==ValueConversion::None&&
            same_type(c->result,frame.value->type);
    }
    bool float_access(const FloatBody& frame,const Expr* e,const Entity* local,unsigned index) {
        const auto* field=floats_.fields[index];
        if(!e||e->kind!=ExprKind::Member||!e->facts||!field||e->facts->entity!=field||
           !checked_type(e->facts->type)||e->facts->flags||
           e->facts->type->cv!=(local?kConst:0)||!same_type(e->facts->type->unqualified,field->type)||
           e->facts->category!=(local?ValueCategory::LValue:ValueCategory::XValue))return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        if(m.op!=TokenKind::OP_DOT||!expected_param_name(m.member,field->name)||
           !(local?writer_id(m.base,local,true):float_read(frame,m.base)))return false;
        return true;
    }
    bool float_exponent(const FloatBody& frame,const Expr* e,const Entity* local) {
        const auto* mask=expected_binary(bare(e),TokenKind::OP_AMP);
        if(!mask||!expansion_value(mask,true)||!int32(mask->facts->type)||
           !expected_literal(mask->right,frame.role==5?"0x8000":"0x7fff")||
           !float_access(frame,mask->left,local,1))return false;
        return true;
    }
    bool float_extended_predicate(const FloatBody& frame,const CompoundItems& body) {
        using K=TokenKind;
        if(body.size!=1||!body[0]||body[0]->kind!=StmtKind::If||
           body[0]->selection_init||body[0]->c_float_settings)return false;
        const auto& branch=static_cast<const IfStmt&>(*body[0]);
        if(branch.consteval_kind!=IfStmt::Consteval::Positive||branch.is_constexpr||branch.constexpr_value||
           branch.condition.expression||branch.condition.declaration||!float_consteval(frame,branch.then_branch))
            return false;
        const unsigned role=frame.role;
        const bool pair=role<=2||role==4;
        const auto* runtime=expansion_block(branch.else_branch,pair?2:1);
        const auto* e=runtime?inert_return((*runtime)[pair?1:0]):nullptr;
        if(!expansion_value(e,true)||!search_type(e->facts->type,SearchType::Bool))return false;
        if(!pair) {
            const auto* test=expected_binary(e,K::OP_NE);
            if(!test||!expected_literal(test->right,role==3?"0x7fff":"0")||
               !float_exponent(frame,test->left,nullptr))return false;
            return true;
        }
        const Expr* init=nullptr;
        const auto* local=float_local(frame,(*runtime)[0],init,false,false);
        const auto* both=expected_binary(e,K::OP_LAND);
        const auto* a=both?expected_binary(both->left,role==4?K::OP_NE:K::OP_EQ):nullptr;
        const auto* b=both?expected_binary(both->right,role==2?K::OP_EQ:K::OP_NE):nullptr;
        if(!local||local->type->cv!=kConst||!a||!b||!expansion_value(a,true)||!expansion_value(b,true))
            return false;
        if(role==4) {
            if(!int32(local->type->unqualified)||!float_exponent(frame,init,nullptr)||
               !writer_id(a->left,local,true)||!expected_literal(a->right,"0")||
               !writer_id(b->left,local,true)||!expected_literal(b->right,"0x7fff"))return false;
        }else if(!same_type(local->type->unqualified,floats_.extended->type)||
                 !float_read(frame,init)||!float_exponent(frame,a->left,local)||!expected_literal(a->right,"0x7fff")||
                 !float_access(frame,b->left,local,0)||!expected_literal(b->right,"0x8000000000000000ul"))return false;
        return true;
    }

    bool float_finish() {
        if(!floats_.detail)return true;
        const auto* c=floats_.extended;
        const auto* uses=analyzer_.native_function_uses();
        if(floats_.count!=18||!c||!floats_.copy||!uses||uses->size()>budget_||
           !trivial_transfer(c,c->move_constructor,false,false))return false;
        budget_-=uses->size();
        const auto* move=c->move_constructor;
        // Only the already reconciled x87 conversion may contribute a
        // sixth reader call and a distinct, implicit lvalue copy.
        const bool client=string_fp_.audited;
        const auto* copy=c->copy_constructor;
        const auto* bits=floats_.functions[2];
        if(move->odr_use_observations!=1||!move->demand_node||!bits||
           string_fp_calls(bits)!=unsigned(client)||string_fp_calls(copy)!=unsigned(client))return false;
        if(client&&(!trivial_transfer(c,copy,false,true)||copy->odr_use_observations!=1||
                    !copy->demand_node||copy->demand_node->function!=copy||!copy->demand_node->call))return false;
        for(const auto* f:{client?nullptr:c->copy_constructor,c->copy_assignment,c->move_assignment,c->destructor})
            if(f&&(!f->implicit||!f->trivial||f->used||f->definition_demanded||f->odr_use_observations||
                   f->demand_node||f->demands||f->last_demand))return false;
        for(const auto* v:analyzer_.demanded_variables())
            if(!v||!step(UINT32_MAX)||v->owner==c->scope||ClassOf(v->type)==c)return false;
        // The demand lists coalesce repeated uses. Reconcile each
        // expression separately before trusting those lists.
        std::unordered_map<const FunctionEntity*,unsigned> roles;
        bool observed[18]{},reader_node[3]{},external_reader=false,external_copy=false;
        for(unsigned i=0;i<18;++i) {
            const auto* f=floats_.functions[i];
            if(!f||!roles.emplace(f,i).second||f->definition_demanded||f->used||
               f->odr_use_observations!=(i<3?5u+unsigned(i==2&&client):0u)||bool(f->demand_node)!=(i<3))return false;
            if(i<3) {
                if(f->demands||f->last_demand)return false;
            }else {
                const auto* n=f->demands;
                const unsigned index=(i-3)/5;
                if(!n||n!=f->last_demand||n->next||!n->call||n->function!=floats_.functions[index])
                    return false;
                if(n->function->demand_node==n)reader_node[index]=true;
            }
        }
        for(const auto& edge:*uses) {
            const auto* target=edge.target;
            if(!target)return false;
            auto row=roles.find(edge.caller);
            if(row==roles.end()) {
                if(edge.caller==move||(copy&&edge.caller==copy))return false;
                if(client&&(target==bits||target==copy)) {
                    auto& hit=target==bits?external_reader:external_copy;
                    if(hit||!string_fp_observed(edge))return false;
                    hit=true;
                }else if(roles.contains(target)||target->owner==c->scope)return false;
                continue;
            }
            const unsigned i=row->second;
            if(!edge.call||i<2)return false;
            unsigned slot=0;
            if(i>=3) {
                slot=i-3;
                if(target!=floats_.functions[slot/5])return false;
            }else if(target==move&&!edge.expression)slot=17;
            else if(target==floats_.copy)slot=edge.expression==floats_.calls[15]?15:16;
            else return false;
            if(observed[slot]||(slot<17&&(!edge.expression||edge.expression!=floats_.calls[slot])))return false;
            observed[slot]=true;
        }
        for(bool hit:observed)if(!hit)return false;
        if(external_reader!=client||external_copy!=client)return false;
        bool moved=false,copied=false,root_reader=false;
        for(const auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function)return false;
            if(client&&n->function==bits) {
                if(!n->call||root_reader)return false;
                root_reader=true;
                if(n==bits->demand_node)reader_node[2]=true;
            }else if(roles.contains(n->function))return false;
            else if(n->function==move) {
                if(moved||!n->call||n!=move->demand_node)return false;
                moved=true;
            }else if(n->function==floats_.copy) {
                if(copied||!n->call)return false;
                copied=true;
            }else if(n->function->owner==c->scope)return false;
        }
        for(bool hit:reader_node)if(!hit)return false;
        if(root_reader!=client||!moved||!copied||!view_projected_.insert(move).second)return false;
        for(const auto* f:floats_.functions)out_.dormant_float_functions.push_back(f);
        out_.dormant_float_functions.push_back(move);
        if(client)out_.dormant_float_functions.push_back(copy);
        out_.dormant_float_edges=18+unsigned(external_reader)+unsigned(external_copy);
        return true;
    }

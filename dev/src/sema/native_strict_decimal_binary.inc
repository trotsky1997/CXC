// SPDX-License-Identifier: Apache-2.0
// Derive the storage choice in the primary. Any selected members
// require their own typed body checks and closed dormant call graph.
    struct BinaryMethods {
        const ClassEntity* instance=nullptr;
        const ClassEntity* choice=nullptr;
        const VariableEntity* raw=nullptr;
        const Type* number=nullptr;
        const Type* storage=nullptr;
        const FunctionEntity* methods[15]{};
        const FunctionEntity* cast=nullptr;
        unsigned traits=0;
    };
    struct BinaryPattern {
        const AliasTemplateEntity* alias=nullptr;
        unsigned width_traits=0;
        BinaryMethods instances[2];
        const ClassEntity* rebound=nullptr;
        const FunctionEntity* width=nullptr;
        ViewSet checked_bits,selected;
        std::vector<Analyzer::NativeFunctionUse> calls;
        const TemplateParameterEntity* parameter=nullptr;
        const Binding* bits=nullptr;
        const ClassEntity* choice=nullptr;
        const VariableEntity* same=nullptr;
        unsigned traits=0;
        bool stored=false;
        const Binding* raw=nullptr;
        const FunctionEntity* methods[15]{};
        const ClassEntity* form=nullptr;
        unsigned requests=0;
        bool seen=false;
    } binary_;
    bool fp_binary_form(const ClassEntity* c) {
        const auto* m=c?c->templ:nullptr;
        if(!rounding_.binary||!m||m->pattern!=rounding_.binary||m->role!=TemplateRole::Specialization||
           !m->dependent||m->partial||m->partials||m->explicit_specialization||m->explicit_instantiation||
           m->extern_instantiation||m->definition||m->definition_parameters||m->alias_stand_in||
           m->definition_state!=FactState::NotStarted||c->complete||c->members||c->scope||
           c->layout!=FactState::NotStarted||m->argument_count!=1||!m->arguments||
           !checked_type(m->arguments[0])||c->name!=rounding_.binary->name||c->owner!=rounding_.binary->owner||
           (binary_.form&&binary_.form!=c)||binary_.requests>=5)return false;
        binary_.form=c;
        ++binary_.requests;
        return true;
    }
#include "sema/native_strict_decimal_binary_selected.inc"
    bool binary_instance(const SpecializationKey& key,const Entity* e) {
        if(e&&e==binary_.choice) {
            const auto* m=binary_.choice->templ;
            if(binary_.stored||key.primary!=m->pattern||key.count!=3||key.arguments!=m->arguments)return false;
            binary_.stored=true;
        }
        if(!rendering_.clients.empty()&&rounding_.binary) {
            if(!binary_.choice||!binary_.choice->templ||!binary_.alias||!binary_.alias->head||
               !binary_width_predicate(key,e))return false;
            if(key.primary==bits_.cast||key.primary==bits_.width)return binary_bit_instance(key,e);
            if(key.primary==binary_.choice->templ->pattern&&key.count==3&&key.arguments&&
               same_type(key.arguments[1],expansion_.word)&&same_type(key.arguments[2],expansion_.wide)&&
               key.arguments[0]&&key.arguments[0]->kind==TypeKind::Value)return binary_store(key,e);
            if(key.primary==rounding_.binary&&e!=binary_.form)return binary_group(key,e);
        }
        if(!rounding_.binary||key.primary!=rounding_.binary)return true;
        if(!binary_.form||e!=binary_.form||binary_.seen||key.count!=1||key.arguments!=binary_.form->templ->arguments||
           binary_.requests!=5||binary_.form->templ->dependent_repeats!=4)return false;
        binary_.seen=true;
        return true;
    }
    bool binary_finish() {
        return binary_.seen==(binary_.form!=nullptr)&&
            (!rounding_.binary||(binary_.stored&&binary_.traits==3))&&binary_calls_finish();
    }
    bool binary_variable(const SpecializationKey& key,const Entity* e) {
        if(!rendering_.clients.empty()&&key.count==2&&key.arguments&&binary_index(key.arguments[0])<2)
            return binary_same(key,e);
        if(!dormant_variable(key,e,2)||!same_type(key.arguments[0],binary_.parameter->type)||
           static_cast<const VariableEntity*>(e)->templ->specialization_repeats)return false;
        const auto* t=key.arguments[1];
        if(!checked_type(t)||t->cv||t->kind!=TypeKind::Fundamental)return false;
        const unsigned bit=t->fundamental==FundamentalType::Float?1:t->fundamental==FundamentalType::Double?2:0;
        if(!bit||(binary_.traits&bit))return false;
        binary_.traits|=bit;
        return true;
    }
    bool binary_predicate(const ClassEntity* c,const Expr* e,bool second) {
        const auto* n=expected_id(e);
        const auto* scope=bits_.cast->owner;
        if(!e||e->explicit_c_extension||e->adl_only||!element_namespace(c->scope,n,scope,1,1)||
           !invoke_component(n->last(),2)||!selector_written_type_arg(n->last().arguments[0],binary_.parameter->name))
            return false;
        const auto& a=n->last().arguments[1];
        if(a.pack||a.expression||!a.type||!selector_empty_declarator(a.type->declarator)||a.type->specifiers.size!=1||
           !search_word(a.type->specifiers[0],second?TokenKind::KW_DOUBLE:TokenKind::KW_FLOAT))return false;
        const auto* entry=graph_.names.find(scope,n->last().identifier);
        const auto* b=entry?entry->value:nullptr;
        if(!b||b->declared_in!=scope||b->kind!=BindingKind::Variable||entry->type||entry->functions||
           !b->entity||b->entity->kind!=EntityKind::Variable||b->introduced_by_using||b->hidden||b->invisible||
           b->name!=n->last().identifier||b->entity->name!=b->name||b->entity->owner!=scope)return false;
        const auto* trait=forwarding_trait(b,GnuTrait{},true);
        if(!trait||(second?trait!=binary_.same:binary_.same!=nullptr))return false;
        binary_.same=trait;
        return true;
    }
    bool binary_assertion(const ClassEntity* c,const Decl* d) {
        using K=TokenKind;
        if(!d||d->kind!=DeclKind::StaticAssert)return false;
        const auto& check=static_cast<const StaticAssertDecl&>(*d);
        const auto* test=expected_binary(check.condition,K::OP_LAND);
        if(!test||check.has_message||check.user_defined_message)return false;
        const auto* finite=expected_binary(test->left,K::OP_LAND);
        const auto* radix=expected_binary(test->right,K::OP_EQ);
        const auto* either=finite?expected_binary(bare(finite->left),K::OP_LOR):nullptr;
        return either&&radix&&binary_predicate(c,either->left,false)&&binary_predicate(c,either->right,true)&&
            fp_numeric(c->scope,binary_.parameter,finite->right,FpNumeric::Iec)&&
            fp_numeric(c->scope,binary_.parameter,radix->left,FpNumeric::Radix)&&expected_literal(radix->right,"2");
    }
    bool binary_choice(const ClassEntity* c,const Decl* d) {
        if(!d||d->kind!=DeclKind::Alias)return false;
        const auto& a=static_cast<const AliasDecl&>(*d);
        const auto* b=a.declared;
        const auto* n=transform_name(a.type);
        const auto* scope=bits_.cast->owner;
        if(a.attributes||!a.name||!a.type||!element_namespace(c->scope,n,scope,1,1)||
           !invoke_component(n->last(),3)||!b||!b->entity||b->name!=a.name||b->entity->name!=b->name||
           b->declared_in!=c->scope||b->entity->owner!=c->scope||b->access!=Access::Public||
           b->kind!=BindingKind::TypeAlias||b->entity->kind!=EntityKind::Typedef||b->hidden||b->invisible||
           b->aligned_alias||b->introduced_by_using||!binding_identity(b)||!same_type(b->type,b->entity->type))return false;
        const auto& args=n->last().arguments;
        const auto* test=expected_binary(args[0].expression,TokenKind::OP_EQ);
        if(args[0].pack||args[0].type||!test||!loan_sizeof(test->left,binary_.parameter->name)||
           !expected_literal(test->right,"4")||!selector_written_type_arg(args[1],expansion_.word_name)||
           !selector_written_type_arg(args[2],expansion_.wide_name))return false;
        const auto* entry=graph_.names.find(scope,n->last().identifier);
        const auto* alias=entry?entry->type:nullptr;
        if(!alias||entry->value||!alias->introduced_by_using||alias->declared_in!=scope||
           alias->kind!=BindingKind::TypeAlias||!alias->entity||alias->entity->kind!=EntityKind::AliasTemplate||
           alias->name!=n->last().identifier||alias->entity->name!=alias->name||alias->hidden||alias->invisible)return false;
        const auto* slot=graph_.names.find(alias->entity->owner,alias->name);
        const auto* source=slot?slot->type:nullptr;
        const auto chosen=bool_selector_forward_aliases_.find(source);
        if(chosen==bool_selector_forward_aliases_.end()||!source||source->entity!=alias->entity)return false;
        const auto selector=bool_selector_patterns_.find(chosen->second);
        if(selector==bool_selector_patterns_.end()||selector->second.enable||!selector->second.partial)return false;
        const auto* ty=b->type;
        if(!checked_type(ty)||ty->kind!=TypeKind::TemplateParameter||ty->cv||!ty->entity||
           ty->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* bits=static_cast<const TemplateParameterEntity*>(ty->entity);
        if(bits->non_type||bits->pack||bits->template_template||!bits->qualifier||!bits->canonical||
           bits->name!=selector->second.member||bits->canonical->name!=bits->name||
           !same_type(bits->qualifier,bits->canonical->qualifier))return false;
        const auto* choice=ClassOf(bits->qualifier);
        const auto* m=choice?choice->templ:nullptr;
        if(!m||m->pattern!=chosen->second||!m->dependent||m->role!=TemplateRole::Specialization||
           m->dependent_repeats||m->explicit_instantiation||m->extern_instantiation||m->explicit_specialization||
           m->partial||m->alias_stand_in||m->definition||m->definition_parameters||m->argument_count!=3||
           !m->arguments||choice->complete||choice->scope||choice->layout!=FactState::NotStarted||
           m->definition_state!=FactState::NotStarted||!same_type(choice->type,bits->qualifier)||
           !same_type(m->arguments[1],expansion_.word)||!same_type(m->arguments[2],expansion_.wide))return false;
        const auto* t=m->arguments[0];
        if(!checked_type(t)||t->kind!=TypeKind::TemplateParameter||!t->entity||
           t->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* ph=static_cast<const TemplateParameterEntity*>(t->entity);
        if(!ph->non_type||ph->pack||ph->template_template||ph->qualifier||!ph->canonical||
           ph->expression!=args[0].expression||ph->expression_scope!=c->scope||!same_type(t,ph->type)||
           (ph->value_type&&!search_type(ph->value_type,SearchType::Bool)))return false;
        binary_.choice=choice;
        binary_.alias=static_cast<const AliasTemplateEntity*>(alias->entity);
        if(!binary_.alias->head)return false;
        binary_.bits=b;
        return true;
    }
    bool binary_field(const ClassEntity* c,const Decl* d) {
        if(!d||d->kind!=DeclKind::Simple)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(decl.attributes||decl.decomposition||decl.declarators.size!=1||decl.specifiers.size!=1||
           !view_named(decl.specifiers[0],binary_.bits->name))return false;
        const auto& item=decl.declarators[0];
        const auto* b=item.declared;
        const auto* m=c->members;
        if(!b||b->kind!=BindingKind::Variable||item.initializer||!b->entity||!b->name||
           b->entity->kind!=EntityKind::Variable||b->entity->owner!=c->scope||b->declared_in!=c->scope||
           b->access!=Access::Public||b->hidden||b->invisible||b->introduced_by_using||!binding_identity(b)||
           !probe_name(item.declarator,b,c->scope,false)||!same_type(b->type,binary_.bits->type)||
           !m||m->next||m->variable!=b->entity||m->packed||m->overlapping||m->bit_field||m->ordinal||
           m->access!=Access::Public)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!v->member||v->data_member!=m||v->alignment_request||v->is_static||v->bit_field||v->is_mutable||
           v->is_thread_local||v->is_extern||v->is_constexpr||v->is_constinit||v->constructor||
           v->name!=b->name||!same_type(v->type,b->type))return false;
        binary_.raw=b;
        return true;
    }
    bool binary_result(const FunctionEntity* f,const DeclSpecifier& spec,unsigned i) {
        const auto* t=f->type->element;
        if(!checked_type(t)||t->cv)return false;
        if(i==2||i==3||i==11||i==14)return int32(t)&&search_word(spec,TokenKind::KW_INT);
        if(i==9||i==12)return search_type(t,SearchType::Bool)&&search_word(spec,TokenKind::KW_BOOL);
        if(i==13)return same_type(t,expansion_.wide)&&view_named(spec,expansion_.wide_name);
        return same_type(t,binary_.bits->type)&&view_named(spec,binary_.bits->name);
    }
    bool binary_method(const ClassEntity* c,const Decl* d,unsigned i) {
        using K=TokenKind;
        if(!d||d->kind!=DeclKind::Function)return false;
        const auto& method=static_cast<const FunctionDecl&>(*d);
        const auto* f=function(method.declared);
        const bool stat=i<7;
        const auto* x=method.declarator;
        if(method.attributes||!view_method_type(method.declared,f,x,false,c)||!x->pointers.empty()||
           method.declared->access!=Access::Public||!expected_param_name(x->name,f->name)||
           !explicit_abi_supported(f)||f->constructor||f->is_static!=stat||f->is_operator||f->nothrow||
           f->has_implicit_object()==stat||f->body!=&method.body||f->body->ctor_initializer||
           f->body->body->items.size!=1||f->type->function_cv!=(stat?0:kConst)||f->type->param_count||
           f->default_arguments||f->parameters->has_defaults||f->scope->bindings||
           RequiresClause(&x->suffixes[0])||method.specifiers.size!=2u+stat||
           (stat&&!search_word(method.specifiers[0],K::KW_STATIC))||
           !search_word(method.specifiers[stat],K::KW_CONSTEXPR)||
           !binary_result(f,method.specifiers[1+stat],i))return false;
        binary_.methods[i]=f;
        const auto* e=inert_return(f->body->body->items[0]);
        if(!e||e->facts)return false;
        if(i==2||i==3) {
            const auto* minus=expected_binary(e,K::OP_MINUS);
            return minus&&expected_literal(minus->right,"1")&&fp_numeric(f->scope,binary_.parameter,minus->left,
                i==2?FpNumeric::Digits:FpNumeric::MaxExponent);
        }
        return binary_expression(e,i);
    }
    bool binary_term(const ExpansionFrame& env,const Expr* e,Part p,
                     const ExpansionTerm*& next,const ExpansionTerm* end) {
        using K=TokenKind;using P=Part;
        if(e->facts)return false;
        if(p==P::ByteSize)return loan_sizeof(e,binary_.parameter->name);
        if(p==P::Raw)return binary_.raw&&unqualified_id(e,binary_.raw->name);
        if(p==P::Complement) {
            if(e->kind!=ExprKind::Unary)return false;
            const auto& op=static_cast<const UnaryExpr&>(*e);
            return op.op==K::OP_COMPL&&!op.alternative&&expansion_term(env,op.operand,next,end);
        }
        if(p==P::BitOne||p==P::ToInt) {
            if(e->kind!=ExprKind::FunctionalCast)return false;
            const auto& x=static_cast<const FunctionalCastExpr&>(*e);
            if(x.compound_type||x.compound_storage||x.list()||x.arguments.size!=1||x.type.size!=1)return false;
            if(p==P::BitOne)return view_named(x.type[0],binary_.bits->name)&&expected_literal(x.arguments[0],"1");
            return search_word(x.type[0],K::KW_INT)&&expansion_term(env,x.arguments[0],next,end);
        }
        const unsigned ids[]={2,3,4,5,6,10,11};
        if(p<P::Fraction||p>P::BinaryExponent)return false;
        const auto* f=binary_.methods[ids[unsigned(p)-unsigned(P::Fraction)]];
        const auto* call=writer_call(e,0,nullptr);
        return f&&call&&unqualified_id(call->callee,f->name);
    }
    bool binary_expression(const Expr* e,unsigned i,const BinaryMethods* selected=nullptr) {
        using K=TokenKind;using P=Part;
        ExpansionFrame env{};
        env.f=selected?selected->methods[i]:binary_.methods[i];
        switch(i) {
        case 4:return binary_rule(env,e,selected,{K::OP_LSHIFT,P::BitOne,P::Fraction});
        case 5:return binary_rule(env,e,selected,{K::OP_LSHIFT,P::BitOne,K::OP_MINUS,K::OP_STAR,"8",P::ByteSize,"1"});
        case 6:return binary_rule(env,e,selected,{K::OP_MINUS,P::Sign,P::Implicit});
        case 9:return binary_rule(env,e,selected,{K::OP_NE,K::OP_AMP,P::Raw,P::Sign,"0"});
        case 10:return binary_rule(env,e,selected,{K::OP_AMP,P::Raw,P::Complement,P::Sign});
        case 11:return binary_rule(env,e,selected,{P::ToInt,K::OP_RSHIFT,P::MagnitudeCall,P::Fraction});
        case 12:return binary_rule(env,e,selected,{K::OP_LT,P::MagnitudeCall,P::Infinity});
        case 13:return binary_rule(env,e,selected,{K::OP_BOR,K::OP_AMP,P::Raw,K::OP_MINUS,P::Implicit,"1",
                                            P::Select,P::BinaryExponent,P::Implicit,"0"});
        case 14:return binary_rule(env,e,selected,{K::OP_MINUS,K::OP_MINUS,
                                            P::Select,P::BinaryExponent,P::BinaryExponent,"1",P::Bias,P::Fraction});
        default:return false;
        }
    }
    bool binary_constructor(const ClassEntity* c,const Decl* decl) {
        using K=TokenKind;
        if(!decl||decl->kind!=DeclKind::SpecialMember)return false;
        const auto& d=static_cast<const SpecialMemberDecl&>(*decl);
        const auto* f=function(d.declared);
        const auto* x=d.declarator;
        if(!d.definition||d.initializer||d.attributes||!view_method_type(d.declared,f,x,false,c)||
           !f->constructor||f->is_static||!f->is_explicit||f->defaulted||f->deleted||f->nothrow||
           !explicit_abi_supported(f)||d.declared->access!=Access::Public||d.name!=x->name||
           !expected_param_name(d.name,c->name)||!x->pointers.empty()||d.specifiers.size!=2||
           !search_word(d.specifiers[0],K::KW_CONSTEXPR)||!search_word(d.specifiers[1],K::KW_EXPLICIT)||
           f->body!=&d.body||!d.body.body->items.empty()||!d.body.ctor_initializer||
           d.body.ctor_initializer->initializers.size!=1||f->parameters->has_defaults||f->type->param_count!=1||
           !IsVoid(f->type->element)||f->type->function_cv||RequiresClause(&x->suffixes[0]))return false;
        const auto* arg=f->parameters->parameters[0];
        const auto* b=f->scope->bindings;
        if(!arg||arg->default_argument||arg->explicit_object||arg->specifiers.size!=1||
           !view_named(arg->specifiers[0],binary_.parameter->name)||!b||!b->name||b->next||
           !probe_name(arg->declarator,b,f->scope,false)||
           !exchange_parameter(f->scope,b,b->name,f->type->params[0])||
           !same_type(b->type,binary_.parameter->type))return false;
        const auto& init=d.body.ctor_initializer->initializers[0];
        if(init.braced||init.list||init.pack||init.arguments.size!=1||
           !expected_param_name(init.name,binary_.raw->name))return false;
        const auto* call=writer_call(init.arguments[0],1,nullptr);
        const auto* name=call?expected_id(call->callee):nullptr;
        const auto* cast=bits_.cast;
        if(!name||!element_namespace(f->scope,name,cast->owner,1,1)||
           !invoke_component(name->last(),1)||name->last().identifier!=cast->name||
           !selector_written_type_arg(name->last().arguments[0],binary_.bits->name)||
           !element_lookup(f->scope,c->scope,binary_.bits->name,name->location)||
           !writer_id(call->arguments[0],b->entity,false))return false;
        const auto* section=graph_.names.find(cast->owner,cast->name);
        if(!section||!section->functions||section->functions->next||
           function(section->functions->binding)!=cast)return false;
        binary_.methods[8]=f;
        return true;
    }
    bool binary_template(const TemplateDecl& t,const Scope* owner) {
        if(!expansion_.primary||expansion_.primary->owner!=owner||rounding_.binary||!bits_.cast||
           !t.parameters||t.parameters->parameters.size!=1||TemplateConstraint(t)||
           !t.declaration||t.declaration->kind!=DeclKind::Class)return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||w->members.size!=15||!plain_name(w->name)||w->name->qualified()||
           w->attributes||w->storage||w->final||w->pack||w->has_base_clause||!w->bases.empty())return false;
        const auto* entry=graph_.names.find(owner,w->name->last().identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||entry->type!=tag||entry->value||!tag->entity||tag->entity->kind!=EntityKind::Class||
           !IsClassTemplate(tag)||tag->hidden||tag->invisible||tag->introduced_by_using||
           !isolated_at(owner,tag->ordinal)||!binding_identity(tag))return false;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        const auto* m=c->templ;
        if(!m||m->definition!=w||m->role!=TemplateRole::Template||m->pattern||m->partial||m->partials||
           m->partial_positions||m->alias_stand_in||m->explicit_specialization||m->explicit_instantiation||
           m->extern_instantiation||c->owner!=owner||c->name!=tag->name||!c->scope||
           c->scope->parent!=m->definition_parameters||!sequence_head(t,m->head,owner,1,false,false,false)||
           m->head->parameters[0]->owner!=m->definition_parameters||c->scope->directives||
           !c->complete||c->dynamic||c->polymorphic||c->storage||c->inherits_constructors||
           c->contains_volatile_or_union||c->dependent_bases||c->bases||c->base_count||c->member_count!=1||
           c->alignment_request||c->pack||c->packed||c->may_alias||!checked_type(c->type)||
           c->type->kind!=TypeKind::Class||c->type->cv||ClassOf(c->type)!=c)return false;
        binary_.parameter=m->head->parameters[0];
        if(!binary_choice(c,w->members[0])||!binary_assertion(c,w->members[1])||
           !binary_field(c,w->members[7])||!binary_constructor(c,w->members[8]))return false;
        for(unsigned i=2;i<15;++i) {
            if(i==7||i==8)continue;
            if(!binary_method(c,w->members[i],i))return false;
        }
        rounding_.binary=c;
        ++out_.lookup_identity_checks;
        return true;
    }

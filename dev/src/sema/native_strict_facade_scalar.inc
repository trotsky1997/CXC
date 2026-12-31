// SPDX-License-Identifier: Apache-2.0
// Closed, dormant integral projections plus an optional binary64 bit
// reader. No specialization may be requested by a client, even as a type.
    struct ScalarProjections {
        const Scope* scope=nullptr;
        const ClassEntity* primary=nullptr;
        const ClassEntity* forms[5]{};
        const Binding *word=nullptr,*bits=nullptr;
        unsigned claims=0;
    } projections_;
    const Binding* projection_alias(const Scope* context,const DeclSpecifier& s,FundamentalType kind) {
        const auto* n=s.kind==DeclSpecKind::Name?s.name:nullptr;
        if(!n||n->components.size!=2||!invoke_component(n->last(),0))return nullptr;
        const auto* ns=invoke_namespace(graph_.global,n->components[0]);
        if(!ns||!element_namespace(context,n,ns,1)||!isolated_at(ns,0))return nullptr;
        const auto* id=n->last().identifier;
        const auto* e=graph_.names.find(ns,id);
        const auto* g=graph_.names.find(graph_.global,id);
        const auto* b=e?e->type:nullptr;
        const auto* source=g?g->type:nullptr;
        uint64_t size=0,align=0;
        if(!b||!source||e->value||e->functions||e->tag||g->value||g->functions||g->tag||
           b->name!=id||source->name!=id||b->declared_in!=ns||source->declared_in!=graph_.global||
           !b->introduced_by_using||source->introduced_by_using||source->hidden||source->invisible||
           b->hidden||b->invisible||b->aligned_alias||source->aligned_alias||!binding_identity(source)||
           !b->entity||b->entity!=source->entity||b->entity->kind!=EntityKind::Typedef||
           b->entity->owner!=graph_.global||b->entity->name!=id||!same_type(source->type,b->entity->type)||
           !same_type(source->type,b->type)||!float_fundamental(b->type,kind)||
           !analyzer_.object_layout(b->type,size,align)||size!=align||
           size!=(kind==FundamentalType::UnsignedChar?1u:8u))return nullptr;
        return b;
    }
    const DeclSpecifier* projection_type(const TypeId* t) const {
        return t&&t->specifiers.size==1&&selector_empty_declarator(t->declarator)?&t->specifiers[0]:nullptr;
    }
    const DeclSpecifier* projection_size(const Expr* e) {
        if(!e||e->kind!=ExprKind::Sizeof||!e->facts||e->facts->value!=8||
           !wide_unsigned(e->facts->type)||!plain_prvalue(e))return nullptr;
        const auto& x=static_cast<const SizeofExpr&>(*e);
        return x.operand?nullptr:projection_type(x.type);
    }
    bool projection_assertion(const StaticAssertDecl& d,const Scope* owner) {
        using K=TokenKind;
        auto& s=projections_;
        if(!tag_mode(owner)||d.user_defined_message||!d.condition||!step(d.location))return false;
        if(!s.scope) {
            const auto* eq=expected_binary(d.condition,K::OP_EQ);
            const auto* spec=eq?projection_size(eq->left):nullptr;
            if(!d.has_message||!spec||!expected_literal(eq->right,"8"))return false;
            const auto* b=projection_alias(owner,*spec,FundamentalType::UnsignedLongInt);
            if(!b)return false;
            s.scope=owner;
            s.word=b;
        }else {
            const auto* both=expected_binary(d.condition,K::OP_LAND);
            const auto* a=both?expected_binary(both->left,K::OP_EQ):nullptr;
            const auto* b=both?expected_binary(both->right,K::OP_EQ):nullptr;
            const auto* left=a?projection_size(a->left):nullptr;
            const auto* right=a?projection_size(a->right):nullptr;
            const auto* width=b?projection_size(b->left):nullptr;
            if(s.scope!=owner||d.has_message||s.bits||s.claims!=15||!left||!right||!width||
               !search_word(*left,K::KW_DOUBLE)||!search_word(*width,K::KW_DOUBLE)||
               !expected_literal(b->right,"8"))return false;
            const auto* bits=projection_alias(owner,*right,FundamentalType::UnsignedLongInt);
            if(!bits)return false;
            s.bits=bits;
        }
        ++out_.constant_value_checks;
        return true;
    }
    static bool projection_value(const Expr* e,FundamentalType type,FundamentalType result,
                                 bool init=false,const Entity* v=nullptr) {
        const auto* f=e?e->facts:nullptr;
        const auto* cv=f?f->conversion:nullptr;
        if(!cv||e->adl_only||e->explicit_c_extension||f->entity!=v||
           f->category!=(v?ValueCategory::LValue:ValueCategory::PRValue)||
           !f->type||!float_fundamental(f->type->unqualified,type)||f->type->cv!=(v?v->type->cv:0)||
           cv->form!=ConversionForm::Standard||cv->argument||cv->after||cv->constructor||cv->ambiguous||
           cv->first!=(v?LvalueTransform::LvalueToRvalue:LvalueTransform::None)||
           cv->second!=(type==result?ValueConversion::None:ValueConversion::IntegralConversion)||
           cv->initialization!=init||!float_fundamental(cv->result,result))return false;
        return !v||writer_id(e,v,true);
    }
    bool projection_cast(const Scope* scope,const Expr* e,const Entity* v,bool init) {
        constexpr auto word=FundamentalType::UnsignedLongInt;
        if(!v||!e||e->kind!=ExprKind::Cast||!projection_value(e,word,word,init))return false;
        const auto& x=static_cast<const CastExpr&>(*e);
        const auto* spec=projection_type(x.type);
        return x.cast==TokenKind::KW_STATIC_CAST&&spec&&projection_alias(scope,*spec,word)==projections_.word&&
            projection_value(x.operand,v->type->fundamental,word,false,v);
    }
    bool projection_double(const FunctionEntity* f,const Entity* parameter,const Expr* ret) {
        using K=TokenKind;using F=FundamentalType;
        constexpr auto word=F::UnsignedLongInt;
        const auto* scope=f->scope->children;
        const auto* d=static_cast<const SimpleDecl*>(iterator_declaration(f->body->body->items[0],DeclKind::Simple));
        uint64_t size=0,align=0;
        if(!analyzer_.object_layout(parameter->type,size,align)||size!=8||align!=8||
           !d||d->attributes||d->decomposition||d->specifiers.size!=2||d->declarators.size!=1||
           !search_word(d->specifiers[0],K::KW_CONST)||
           projection_alias(scope,d->specifiers[1],word)!=projections_.bits)return false;
        const auto& item=d->declarators[0];
        const auto* b=item.declared;
        const auto* init=item.initializer;
        if(!b||scope->bindings!=b||b->next||b->declared_in!=scope||!binding_identity(b)||
           !b->name||b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
           b->entity->owner!=scope||!probe_name(item.declarator,b,scope,false)||!item.declarator->pointers.empty()||
           !same_type(b->type,b->entity->type)||b->type->cv!=kConst||!float_fundamental(b->type->unqualified,word)||
           !init||init->kind!=InitializerKind::Assign||!init->expression||init->expression->kind!=ExprKind::BuiltinTrait||
           !projection_value(init->expression,word,word,true))return false;
        const auto& x=static_cast<const BuiltinTraitExpr&>(*init->expression);
        const auto* spec=x.types.size==1?projection_type(x.types[0]):nullptr;
        if(x.trait!=GnuTrait::BitCast||!spec||projection_alias(scope,*spec,word)!=projections_.bits||
           !projection_value(x.operand,F::Double,F::Double,true,parameter)||!ret||ret->kind!=ExprKind::Conditional||
           !projection_value(ret,word,word,true))return false;
        const auto& r=static_cast<const ConditionalExpr&>(*ret);
        const auto* eq=expected_binary(r.condition,K::OP_EQ);
        const auto* mask=eq?expected_binary(bare(eq->left),K::OP_AMP):nullptr;
        if(!mask||!projection_value(eq,F::Bool,F::Bool)||!projection_value(eq->left,word,word)||
           !projection_value(mask,word,word)||!projection_value(mask->left,word,word,false,b->entity)||
           !mask->right||mask->right->kind!=ExprKind::Literal||!projection_value(mask->right,word,word)||
           mask->right->facts->value!=0x7fffffffffffffffULL||!expected_literal(eq->right,"0")||
           !projection_value(eq->right,F::Int,word)||!expected_literal(r.then_expr,"0")||
           !projection_value(r.then_expr,F::Int,word)||!projection_cast(scope,r.else_expr,b->entity,false))return false;
        return true;
    }
    bool projection_method(const FunctionDecl& d,const ClassEntity* c,const DeclSpecifier& input,unsigned i) {
        using F=FundamentalType;using K=TokenKind;
        const auto* f=function(d.declared);
        if(!algorithm_method(d,c,false,false)||!f->nothrow||f->type->param_count!=1||
           f->parameters->has_defaults||f->default_arguments||f->scope->children->children||
           d.body.body->items.size!=(i==4?2u:1u)||
           projection_alias(c->scope,d.specifiers[1],F::UnsignedLongInt)!=projections_.word||
           !same_type(f->type->element,projections_.word->type))return false;
        const auto* x=f->parameters->parameters[0];
        const auto* b=f->scope->bindings;
        const auto* t=f->type->params[0];
        if(!x||x->default_argument||x->explicit_object||x->specifiers.size!=1||!x->declarator||
           !b||b->next||!b->name||!expected_param_name(x->declarator->name,b->name)||
           !x->declarator->pointers.empty()||!x->declarator->suffixes.empty()||x->declarator->attributes||
           x->declarator->nested||!exchange_parameter(f->scope,b,b->name,t))return false;
        const auto& spec=x->specifiers[0];
        if(i==0||i==4) {
            const auto token=i?K::KW_DOUBLE:K::KW_BOOL;
            if(!search_word(input,token)||!search_word(spec,token))return false;
        }else {
            const auto* arg=projection_alias(c->owner,input,t->fundamental);
            if(!arg||arg!=projection_alias(c->scope,spec,t->fundamental)||!same_type(arg->type,t))return false;
        }
        const auto* ret=inert_return(d.body.body->items[unsigned(i==4)]);
        if(i==4)return projection_double(f,b->entity,ret);
        return !f->scope->children->bindings&&projection_cast(f->scope->children,ret,b->entity,true);
    }
    bool projection_specialization(const TemplateDecl& t,const Scope* owner) {
        using F=FundamentalType;using K=TokenKind;
        auto& s=projections_;
        if(!s.scope||s.scope!=owner||!t.declaration||t.kind!=DeclKind::Template||
           t.declaration->kind!=DeclKind::Class||!t.parameters||!t.parameters->parameters.empty()||
           TemplateConstraint(t))return false;
        const auto& d=static_cast<const ClassDecl&>(*t.declaration);
        if(d.specifier.kind!=DeclSpecKind::Class||!d.specifier.class_specifier)return false;
        const auto& w=*d.specifier.class_specifier;
        if(!w.name||w.name->global||w.name->typename_keyword||w.name->dependent_qualifier||
           w.name->components.size!=1||!invoke_component(w.name->last(),1)||w.key!=K::KW_STRUCT||
           w.members.size!=1||!w.members[0]||w.members[0]->kind!=DeclKind::Function||w.final||w.pack||
           w.storage||w.has_base_clause||!w.bases.empty()||w.attributes||!step(t.location))return false;
        const auto& n=w.name->last();
        const auto& arg=n.arguments[0];
        const auto* input=projection_type(arg.type);
        const auto* primary=alloc_tag(owner,n.identifier);
        const auto& method=static_cast<const FunctionDecl&>(*w.members[0]);
        const auto* fn=function(method.declared);
        if(!input||arg.pack||arg.expression||!primary||!forwards_.contains(primary)||
           (s.primary&&s.primary!=primary)||!fn||!fn->type||fn->type->param_count!=1||
           !fn->type->params||!fn->type->params[0])return false;
        const auto* type=fn->type->params[0];
        constexpr F kinds[5]={F::Bool,F::LongInt,F::UnsignedLongInt,F::UnsignedChar,F::Double};
        unsigned i=0;
        while(i!=5&&!float_fundamental(type,kinds[i]))++i;
        if(i==5||s.forms[i]||(i==4&&!s.bits))return false;
        const auto* c=analyzer_.existing_unary_class_specialization(primary,type);
        const auto* f=c?c->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||!f->explicit_specialization||f->pattern!=primary||
           f->head||f->definition||f->definition_parameters||f->dependent||f->dependent_repeats||
           f->specialization_location!=n.location||!f->binding||!f->binding->hidden||
           f->binding->entity!=c||!same_type(f->binding->type,c->type)||f->definition_state!=FactState::Done||
           f->primary_arguments||f->argument_count!=1||!f->arguments||!same_type(f->arguments[0],type)||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->partial||c->owner!=owner||
           c->key!=w.key||c->name!=n.identifier||!c->complete||!c->empty||!c->scope||
           c->scope->parent!=owner||c->scope->entity!=c||c->scope->directives||c->user_declared_constructor||
           c->dynamic||c->polymorphic||c->members||c->bases||c->layout!=FactState::NotStarted||
           !c->destructor||!c->destructor->trivial||!c->destructor->implicit||c->destructor->used||
           c->destructor->definition_demanded||!projection_method(method,c,*input,i))return false;
        s.primary=primary;
        s.forms[i]=c;
        s.claims|=1u<<i;
        out_.dormant_scalar_projections.push_back(fn);
        ++out_.lookup_identity_checks;
        return true;
    }
    bool projection_class(const ClassEntity* c) const {
        return c&&projections_.primary&&(c==projections_.primary||(c->templ&&c->templ->pattern==projections_.primary));
    }
    bool projection_instance(const SpecializationKey& k,const Entity* e) {
        if(!projections_.primary||k.primary!=projections_.primary)return true;
        for(unsigned i=0;i<5;++i) {
            const auto* c=projections_.forms[i];
            if(!c||c!=e)continue;
            if(k.count!=1||k.arguments!=c->templ->arguments||!(projections_.claims&(1u<<i)))return false;
            projections_.claims^=1u<<i;
            return true;
        }
        return false;
    }
    bool projection_finish() {
        if(!projections_.scope)return true;
        return projections_.claims==(projections_.bits?31u:15u)&&
            forwards_.transfer_projection(projections_.primary);
    }

// SPDX-License-Identifier: Apache-2.0
// One private pointer initialized once, only from a named lvalue.
// No executable ownership, conversion, or lifetime is inferred here.
    bool callable_field(const ClassEntity* c,const Decl* member,const TemplateParameterEntity* p) {
        const auto* m=c->members;
        if(!member||member->kind!=DeclKind::Simple||!m||m->next||m!=c->last_member||m->ordinal||
           m->access!=Access::Private||m->bit_field||m->packed||m->overlapping||
           !m->variable||m->variable->kind!=EntityKind::Variable)return false;
        const auto& field=static_cast<const SimpleDecl&>(*member);
        if(field.attributes||field.decomposition||field.declarators.size!=1||field.specifiers.size!=1||
           !view_named(field.specifiers[0],p->name))return false;
        const auto& x=field.declarators[0];
        const auto* b=x.declared;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        const auto* entry=v->name?graph_.names.find(c->scope,v->name):nullptr;
        if(x.initializer||!cast_reference_declarator(x.declarator,TokenKind::OP_STAR,false,false)||
           !entry||entry->value!=b||!b||b->name!=x.declarator->name->last().identifier||b->entity!=v||
           b->kind!=BindingKind::Variable||b->access!=Access::Private||b->declared_in!=c->scope||
           b->name!=v->name||v->owner!=c->scope||!binding_identity(b)||!v->member||v->is_static||v->is_mutable||
           v->member_initializer||v->alignment_request||v->data_member!=m||!same_type(b->type,v->type)||
           !same_type(alloc_pointee(v->type),p->type))return false;
        callable_.field=v->name;
        return true;
    }
    bool callable_ctor(const ClassEntity* c,const SpecialMemberDecl& d,const TemplateParameterEntity* p,bool deleted) {
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* decl=d.declarator;
        if(d.attributes||d.specifiers.size!=unsigned(!deleted)||
           (!deleted&&!search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR))||
           !view_method_type(b,f,decl,false,c)||!f->constructor||!f->has_implicit_object()||
           b->access!=Access::Public||d.name!=decl->name||!expected_param_name(d.name,c->name)||
           !decl->pointers.empty()||f->nothrow==deleted||f->exception_spec==deleted||f->deleted!=deleted||
           f->is_explicit||f->type->param_count!=1||f->type->function_cv||f->parameters->has_defaults||
           f->default_arguments||f->defaulted||!IsVoid(f->type->element)||!explicit_abi_supported(f)||
           f->deletion_diagnostic||!access_.methods.insert(f).second)return false;
        const auto* x=f->parameters->parameters[0];
        const auto* type=f->type->params[0];
        const auto* q=x?x->declarator:nullptr;
        if(!q||q->abstract||q->nested||q->attributes||q->pack!=PackPosition::None||q->c_prototype_star||
           q->c_nested_type_attributes||q->pointers.size!=1||!q->suffixes.empty()||x->default_argument||
           x->explicit_object||x->specifiers.size!=1||!view_named(x->specifiers[0],p->name)||
           !checked_type(type)||type->cv||!same_type(type->element,p->type)||
           type->kind!=(deleted?TypeKind::RValueReference:TypeKind::LValueReference))return false;
        const auto& ptr=q->pointers[0];
        if(ptr.kind!=(deleted?TokenKind::OP_LAND:TokenKind::OP_AMP)||ptr.alternative||
           ptr.class_name||ptr.atomic||!ptr.cv.empty())return false;
        if(deleted)return !q->name&&!d.definition&&!f->definition_location&&d.initializer&&
            d.initializer->kind==InitializerKind::Delete&&!d.initializer->expression&&d.initializer->arguments.empty()&&
            !d.body.ctor_initializer&&!d.body.body&&!d.body.try_block;
        const auto* init=d.body.ctor_initializer;
        if(!plain_name(q->name)||q->name->qualified()||!d.definition||d.initializer||f->body!=&d.body||
           f->definition_location!=d.location+1||f->definition_ordinal!=b->ordinal||!init||init->initializers.size!=1||
           !d.body.body->items.empty()||!f->scope->children||f->scope->children->bindings||
           f->scope->children->children||f->scope->children->directives)return false;
        const auto* name=q->name->last().identifier;
        const auto& first=init->initializers[0];
        if(first.braced||first.pack||first.list||first.arguments.size!=1||
           !expected_param_name(first.name,callable_.field)||!exchange_parameter(f->scope,f->scope->bindings,name,type)||
           f->scope->bindings->next||name==callable_.field||name==p->name)return false;
        const auto* addr=alloc_call(first.arguments[0],1);
        return alloc_builtin(addr,GnuBuiltin::AddressOf)&&iterator_id(addr->arguments[0],name);
    }
    bool callable_get(const ClassEntity* c,const FunctionDecl& d,const TemplateParameterEntity* p) {
        const auto* b=d.declared;
        const auto* f=function(b);
        if(d.attributes||d.specifiers.size!=2||!search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR)||
           !view_named(d.specifiers[1],p->name)||!cast_reference_declarator(d.declarator,TokenKind::OP_AMP,false,true)||
           !view_method_type(b,f,d.declarator,false,c)||f->name!=d.declarator->name->last().identifier||
           f->constructor||f->conversion||f->is_operator||!f->has_implicit_object()||!f->nothrow||!f->exception_spec||
           f->type->param_count||f->type->function_cv!=kConst||f->body!=&d.body||d.body.ctor_initializer||
           f->definition_location!=d.location+1||f->definition_ordinal!=b->ordinal||b->access!=Access::Public||
           !explicit_abi_supported(f)||f->scope->bindings||!f->scope->children||
           f->scope->children->bindings||f->scope->children->directives||f->scope->children->children||
           !same_type(alloc_pointee(f->type->element,true),p->type)||d.body.body->items.size!=1||
           !iterator_id(endpoint_indirect(inert_return(d.body.body->items[0])),callable_.field)||
           !access_.methods.insert(f).second)return false;
        callable_.getter=f;
        return true;
    }
    bool callable_conversion(const ClassEntity* c,const SpecialMemberDecl& d,const TemplateParameterEntity* p) {
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* n=d.name;
        if(d.attributes||d.specifiers.size!=1||!search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR)||
           !view_method_type(b,f,d.declarator,false,c)||!n||d.declarator->name!=n||n->qualified()||
           n->components.size!=1||n->last().kind!=NameComponentKind::Conversion||!d.declarator->pointers.empty()||
           !up_unary(n->last().conversion,p->name,TokenKind::OP_AMP)||!d.definition||d.initializer||
           f->constructor||!f->conversion||f->is_operator||!f->has_implicit_object()||f->is_explicit||
           !f->nothrow||!f->exception_spec||f->type->param_count||f->type->function_cv!=kConst||
           f->body!=&d.body||d.body.ctor_initializer||f->definition_location!=d.location+1||
           f->definition_ordinal!=b->ordinal||b->access!=Access::Public||
           !explicit_abi_supported(f)||f->scope->bindings||!f->scope->children||
           f->scope->children->bindings||f->scope->children->directives||f->scope->children->children||
           !same_type(f->type->element,callable_.getter->type->element)||d.body.body->items.size!=1||
           !access_.methods.insert(f).second)return false;
        const auto* call=loan_call(inert_return(d.body.body->items[0]),0);
        return call&&iterator_id(call->callee,callable_.getter->name);
    }
    bool callable_reference(const TemplateDecl& t,const Scope* owner,const ClassSpecifier& w) {
        if(!callable_.invoke||callable_.reference||w.members.size!=8)return false;
        const auto* c=inert_record_primary(t,owner,&w,1,false,TokenKind::KW_CLASS,false,nullptr,true,false,CallableRecord::Reference);
        if(!c||c->empty||c->member_count!=1||!c->user_declared_constructor||c->destructor||
           !isolated_at(owner,c->templ->definition_ordinal))return false;
        const auto* p=c->templ->head->parameters[0];
        const auto& m=w.members;
        for(const auto* d:m)if(!d||!step(d->location))return false;
        if(m[1]->kind!=DeclKind::Access||static_cast<const AccessDecl*>(m[1])->access!=TokenKind::KW_PUBLIC||
           m[2]->kind!=DeclKind::Alias||m[3]->kind!=DeclKind::SpecialMember||m[4]->kind!=DeclKind::SpecialMember||
           m[5]->kind!=DeclKind::Function||m[6]->kind!=DeclKind::SpecialMember||m[7]->kind!=DeclKind::Template||
           !callable_field(c,m[0],p)||!selector_member(c,static_cast<const AliasDecl&>(*m[2]),p)||
           static_cast<const AliasDecl&>(*m[2]).declared->access!=Access::Public||
           !callable_ctor(c,static_cast<const SpecialMemberDecl&>(*m[3]),p,false)||
           !callable_ctor(c,static_cast<const SpecialMemberDecl&>(*m[4]),p,true)||
           !callable_get(c,static_cast<const FunctionDecl&>(*m[5]),p)||
           !callable_conversion(c,static_cast<const SpecialMemberDecl&>(*m[6]),p))return false;
        const auto& method=static_cast<const TemplateDecl&>(*m[7]);
        if(!method.parameters||TemplateConstraint(method)||!method.declaration||
           method.declaration->kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(*method.declaration);
        callable_.reference=c;
        if(!algorithm_method(d,c,false,true,true)||!callable_forwarding(method,d,owner,3))return false;
        ++out_.lookup_identity_checks;
        return true;
    }

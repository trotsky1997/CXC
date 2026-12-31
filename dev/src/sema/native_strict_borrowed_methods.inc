// SPDX-License-Identifier: Apache-2.0
// Verify each non-template signature against the member entity, its
// lexical form and the prior storage and alias declarations.
    bool loan_request(const ClassEntity* cls,unsigned location,bool defaults) {
        auto& use=loan_.requests[cls];
        if(!use.remaining&&cls->templ->specialization_location!=location)return false;
        if(use.remaining>=UINT8_MAX)return false;
        ++use.remaining;
        use.keys|=defaults?3u:2u;
        return true;
    }
    bool loan_dynamic(const Name* n,const Type* t,const TemplateParameterEntity* arg,bool cv) {
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !sequence_id(n->last(),loan_.primary,1)||!checked_type(t)||t->kind!=TypeKind::Class||t->cv)return false;
        const auto* c=ClassOf(t);
        if(!record_form_identity(loan_.primary,c,false))return false;
        const auto* a=c->templ->arguments;
        if(!a[0]||!a[1]||a[0]->cv!=(cv?kConst:0)||!same_type(a[0]->unqualified,arg->type)||
           a[1]->kind!=TypeKind::Value||a[1]->bound!=UINT64_MAX||!same_type(a[1]->element,loan_.size->value_type))return false;
        const auto& w=n->last().arguments[0];
        if(!cv) {
            if(!selector_written_type_arg(w,arg->name)||(loan_.dynamic&&loan_.dynamic!=c))return false;
            loan_.dynamic=c;
        }else if(!loan_const_type(w,arg->name))return false;
        return loan_request(c,n->last().location,true);
    }
    static bool loan_const_type(const TemplateArgument& a,const Identifier* item) {
        return !a.pack&&!a.expression&&a.type&&a.type->specifiers.size==2&&selector_empty_declarator(a.type->declarator)&&
            search_word(a.type->specifiers[0],TokenKind::KW_CONST)&&view_named(a.type->specifiers[1],item);
    }
    bool loan_free_name(LoanId id) {
        const auto* e=id?graph_.names.find(loan_.primary->scope,id):nullptr;
        return id&&id!=loan_.primary->name&&id!=loan_.size->name&&id!=loan_.item->name&&
            id!=loan_.ref&&id!=loan_.width&&id!=loan_.sentinel&&id!=loan_.valid&&id!=loan_.advance&&id!=loan_.try_slice&&
            (!e||(e->type&&!e->value&&!e->tag&&e->type->kind==BindingKind::TypeAlias)||
             (!e->type&&!e->tag&&e->functions&&(!e->value||e->value->kind==BindingKind::Function)));
    }
    static bool loan_pointer(const Declarator* x,TokenKind k,unsigned count=1) {
        if(!x||x->pointers.size!=count)return false;
        for(unsigned i=0;i<count;++i) {
            const auto& p=x->pointers[i];
            if(p.kind!=(i?TokenKind::OP_AMP:k)||p.alternative||p.atomic||p.class_name||!p.cv.empty())return false;
        }
        return true;
    }
    bool loan_result(const FunctionDecl& d,const FunctionEntity* f,unsigned i) {
        using K=TokenKind;
        const auto* x=d.declarator;
        const auto* result=f->type->element;
        const unsigned start=f->is_static;
        if(d.specifiers.size!=2+start||(start&&!search_word(d.specifiers[0],K::KW_STATIC))||
           !search_word(d.specifiers[start],K::KW_CONSTEXPR)||!checked_type(result)||result->cv)return false;
        const auto& spec=d.specifiers[start+1];
        if(i==9||i==32||i==36||i==37||i==38) {
            const bool ptr=i!=38;
            return loan_pointer(x,ptr?K::OP_STAR:K::OP_AMP)&&view_named(spec,loan_.item->name)&&
                result->kind==(ptr?TypeKind::Pointer:TypeKind::LValueReference)&&same_type(result->element,loan_.item->type);
        }
        if(!x->pointers.empty())return false;
        if(i==33||i==34)return view_named(spec,loan_.width)&&same_type(result,loan_.size->value_type);
        if(i==39||i==40)return view_named(spec,loan_.ref)&&result->kind==TypeKind::LValueReference&&
            same_type(result->element,loan_.item->type);
        if(i>=44)return spec.kind==DeclSpecKind::Name&&loan_dynamic(spec.name,result,loan_.item,false);
        return search_word(spec,K::KW_BOOL)&&scalar(result)&&result->fundamental==FundamentalType::Bool;
    }
    bool loan_parameters(LoanMethod& m,unsigned i) {
        using K=TokenKind;
        const auto* f=m.fn;
        const auto* t=f->type;
        const auto n=i==41||i==43?3u:i==8||i==20||i==42||i==44?2u:i==9||i==38||i==45||i==46?1u:0u;
        if(t->param_count!=n||f->parameters->has_defaults!=(i==44))return false;
        const auto* b=f->scope->bindings;
        for(unsigned j=0;j<n;++j,b=b->next) {
            const auto* p=f->parameters->parameters[j];
            const auto* a=p?p->declarator:nullptr;
            const auto* arg=t->params[j];
            if(!a||!b||!loan_free_name(b->name)||!expected_param_name(a->name,b->name)||
               !exchange_parameter(f->scope,b,b->name,arg)||!checked_type(arg)||arg->cv||
               p->explicit_object||p->specifiers.size!=1||a->abstract||a->nested||a->attributes||
               a->pack!=PackPosition::None||!a->suffixes.empty()||a->c_prototype_star||a->c_nested_type_attributes)return false;
            const auto& spec=p->specifiers[0];
            const auto* init=p->default_argument;
            if(i==44&&j==1) {
                if(!init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||
                   !iterator_id(init->expression,loan_.sentinel))return false;
            }else if(init)return false;
            if(!j&&(i==8||i==20||i==41)) {
                if(!view_named(spec,loan_.item->name)||!loan_pointer(a,K::OP_STAR)||arg->kind!=TypeKind::Pointer||
                   !same_type(arg->element,loan_.item->type))return false;
            }else if(i>=41&&i<=43&&j==n-1) {
                if(arg->kind!=TypeKind::LValueReference||!checked_type(arg->element)||arg->element->cv)return false;
                if(i==42) {
                    if(!loan_pointer(a,K::OP_STAR,2)||!view_named(spec,loan_.item->name)||
                       arg->element->kind!=TypeKind::Pointer||!same_type(arg->element->element,loan_.item->type))return false;
                }else {
                    if(!loan_pointer(a,K::OP_AMP)||spec.kind!=DeclSpecKind::Name)return false;
                    if(i==43) {
                        if(!loan_dynamic(spec.name,arg->element,loan_.item,false))return false;
                    }else if(!same_type(arg->element,loan_.primary->type)||!view_named(spec,loan_.primary->name))return false;
                }
            }else if(!a->pointers.empty()||!view_named(spec,loan_.width)||!same_type(arg,loan_.size->value_type))return false;
            (j==0?m.a:j==1?m.b:m.c)=b->name;
        }
        return !b;
    }
    bool loan_method(const FunctionDecl& d,unsigned i) {
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* a=d.declarator;
        const auto* c=loan_.primary;
        const ConstraintPredicate* pred=nullptr;
        const bool stat=i==8||i==41;
        if(d.attributes||!view_method_type(b,f,a,false,c)||f->is_static!=stat||!f->nothrow||!f->exception_spec||
           f->constructor||f->defaulted||f->deleted||f->body!=&d.body||f->definition_location!=d.location+1||
           d.body.ctor_initializer||b->access!=(i<10?Access::Private:Access::Public)||!explicit_abi_supported(f)||
           f->type->function_cv!=(stat?0:kConst)||f->default_arguments||RequiresClause(&a->suffixes[0])||
           !f->scope->children||f->scope->children->next_sibling||f->scope->children->directives||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,pred)||pred||!loan_.methods.insert(f).second)return false;
        if(!a->name||a->name->qualified()||a->name->components.size!=1)return false;
        if(i==38) {
            const auto& name=a->name->last();
            if(!f->is_operator||name.kind!=NameComponentKind::Operator||name.op!=TokenKind::OP_LSQUARE||
               name.op!=f->operator_token||name.has_arguments||name.template_keyword||name.alternative)return false;
        }else if(f->is_operator||!expected_param_name(a->name,f->name))return false;
        const auto* slot=graph_.names.find(c->scope,f->name);
        if(!slot||!slot->functions||slot->functions->binding!=b||slot->functions->next||slot->type||slot->tag)return false;
        LoanMethod m{f};
        if(!loan_result(d,f,i)||!loan_parameters(m,i)||!loan_body(m,i))return false;
        if(i==8)loan_.valid=f->name;
        if(i==9)loan_.advance=f->name;
        if(i==32)loan_.data=f->name;
        if(i==33)loan_.length=f->name;
        if(i==34)loan_.byte_length=f->name;
        if(i==43)loan_.try_slice=f->name;
        return true;
    }
    bool loan_methods(const ClassSpecifier& w) {
        for(unsigned i=8;i<w.members.size;++i) {
            // Skip access control, aliases, the published extent and the
            // separately checked constructor group.
            if(i>=10&&i<32)continue;
            const auto* d=w.members[i];
            if(d->kind!=DeclKind::Function||!loan_method(static_cast<const FunctionDecl&>(*d),i))return false;
        }
        return true;
    }

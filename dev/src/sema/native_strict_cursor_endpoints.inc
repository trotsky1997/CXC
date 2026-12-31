// SPDX-License-Identifier: Apache-2.0
// A pair of lvalue projections and the corresponding array overloads.
// Bounds are the actual second non-type argument, never a bare pointer.
    bool cursor_size(const DeclSpecifier& spec,const Type* t) {
        if(spec.kind!=DeclSpecKind::Decltype||!spec.operand||spec.operand->kind!=ExprKind::Sizeof||
           !spec.operand->facts||!checked_type(t)||t->kind!=TypeKind::Fundamental||t->cv||
           t->fundamental!=FundamentalType::UnsignedLongInt||!same_type(spec.operand->facts->type,t))return false;
        const auto& z=static_cast<const SizeofExpr&>(*spec.operand);
        return !z.type&&z.parenthesized&&expected_literal(z.operand,"0");
    }
    bool cursor_array_size(const FunctionEntity* f,const TemplateHead* h) {
        using K=TokenKind;
        const auto* p=f->parameters->parameters[0];
        const auto* d=p?p->declarator:nullptr;
        const auto* a=f->type->params[0];
        const auto* element=h->parameters[0];
        const auto* extent=h->parameters[1];
        if(!d||d->name||d->attributes||d->pack!=PackPosition::None||!d->pointers.empty()||d->suffixes.size!=1||
           !d->nested||d->nested->name||!d->nested->suffixes.empty()||!cursor_ptr(d->nested,K::OP_AMP)||
           p->default_argument||p->explicit_object||p->specifiers.size!=2||!cursor_keyword(p->specifiers[0],K::KW_CONST)||
           !cursor_named(p->specifiers[1],element->name)||!checked_type(a)||a->kind!=TypeKind::LValueReference||a->cv)return false;
        const auto& s=d->suffixes[0];
        const auto* arr=a->element;
        if(s.kind!=DeclaratorSuffixKind::Array||s.array_star||s.array_static||s.array_cv||!unqualified_id(s.bound,extent->name)||
           !checked_type(arr)||arr->kind!=TypeKind::Array||arr->cv||arr->runtime_array()||arr->has_array_bound()||
           arr->c_variably_modified||!checked_type(arr->element)||arr->element->cv!=kConst||
           !same_type(arr->element->unqualified,element->type)||!checked_type(arr->owner)||
           arr->owner->kind!=TypeKind::TemplateParameter||!arr->owner->entity||
           arr->owner->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* slot=static_cast<const TemplateParameterEntity*>(arr->owner->entity);
        return slot->named==extent->canonical&&!slot->pending&&slot->expression&&extent_bounds_.contains(slot);
    }
    bool cursor_array(const TemplateDecl& td,const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h,
                      const Expr* result,unsigned which) {
        using K=TokenKind;
        if(!h->parameters[1]||!td.parameters->parameters[1]||h->count!=2||h->trailing_pack!=2||
           !f->nothrow||f->noexcept_pending||f->templ->trailing_result||
           !selector_type_head(td.parameters->parameters[0],h->parameters[0],f->template_parameters,0,false,nullptr,nullptr))
            return false;
        const auto* written=td.parameters->parameters[1];
        const auto* n=h->parameters[1];
        const auto* id=nttp_name(written);
        const auto* e=id?graph_.names.find(f->template_parameters,id):nullptr;
        const auto* b=e?e->value:nullptr;
        if(!id||!b||b->kind!=BindingKind::TemplateValue||b->entity!=n||b->declared_in!=f->template_parameters||
           n->owner!=f->template_parameters||!n->non_type||n->index!=1||n->depth||n->pack||n->template_template||
           !n->canonical||n->canonical->canonical!=n->canonical||n->name!=id||!same_type(n->value_type,b->type)||
           written->specifiers.size!=1||!cursor_size(written->specifiers[0],n->value_type)||written->pack||
           written->default_type||written->default_value)return false;
        const auto* t=f->type->element;
        if(which==2)return cursor_size(d.specifiers[1],t)&&iterator_name(d.declarator,true)&&
            cursor_array_size(f,h)&&iterator_id(result,id);
        if(!cast_reference_declarator(d.declarator,K::OP_STAR,false,true)||
           !cursor_named(d.specifiers[1],h->parameters[0]->name)||t->kind!=TypeKind::Pointer||
           !same_type(t->element,h->parameters[0]->type))return false;
        const auto* source=extent_source(f,h,false);
        if(!source)return false;
        if(!which)return iterator_id(result,source);
        const auto* sum=iterator_binary(result,K::OP_PLUS);
        return sum&&iterator_id(sum->left,source)&&iterator_id(sum->right,id);
    }
    bool cursor_endpoint(const TemplateDecl& td,const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h,
                         const DeclaratorSuffix& suffix) {
        using K=TokenKind;
        auto& cs=cursors_;
        const auto i=cs.access;
        if(!cs.forms[Cursors::Counted]||i>=7||!f->is_constexpr||d.specifiers.size!=2||
           !cursor_keyword(d.specifiers[0],K::KW_CONSTEXPR)||f->parameters->parameters.size!=1||
           f->type->param_count!=1||!f->type->params||!checked_type(f->type->params[0])||f->type->element->cv||
           !h->parameters||h->count!=(i<4?1u:2u)||td.parameters->parameters.size!=h->count||h->trailing_pack!=h->count||
           !h->parameters[0]||h->parameters[0]->owner!=f->template_parameters||h->argument_defaults||
           !isolated_at(f->owner,h->ordinal)||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           suffix.qualifiers.size!=1)return false;
        for(unsigned j=0;j<h->count;++j)if((h->defaults&&h->defaults[j])||(h->default_values&&h->default_values[j]))return false;
        const auto& q=suffix.qualifiers[0];
        const auto* result=cursor_return(d.body.body->items[0]);
        const unsigned which=i<4?i/2:i-4;
        if(i<4) {
            const auto* x=f->parameters->parameters[0];
            const auto* arg=f->type->params[0];
            const bool cv=i%2;
            if(!probe_head(td,h,f->template_parameters,f->owner)||!iterator_name(d.declarator,true)||
               !cursor_keyword(d.specifiers[1],K::KW_AUTO)||f->nothrow||f->noexcept_pending||!f->templ->trailing_result||
               q.kind!=FunctionQualifierKind::TrailingReturn||!x||x->explicit_object||x->default_argument||
               x->specifiers.size!=1+unsigned(cv)||(cv&&!cursor_keyword(x->specifiers[0],K::KW_CONST))||
               !cursor_named(x->specifiers[cv],h->parameters[0]->name)||
               !cast_reference_declarator(x->declarator,K::OP_AMP,false,false)||arg->kind!=TypeKind::LValueReference||
               arg->cv||!checked_type(arg->element)||arg->element->cv!=(cv?kConst:0)||
               !same_type(arg->element->unqualified,h->parameters[0]->type))return false;
            const auto* id=x->declarator->name->last().identifier;
            const Scope* proto=nullptr;
            const auto* e=endpoint_decltype(f->type->element,q.trailing,proto);
            if(!proto||proto->parent!=f->template_parameters||proto->directives||
               !exchange_parameter(proto,proto->bindings,id,arg)||proto->bindings->next||
               !exchange_parameter(f->scope,f->scope->bindings,id,arg)||f->scope->bindings->next||
               graph_.names.find(f->template_parameters,id)||!loan_read(result,id,f->name)||!loan_read(e,id,f->name))
                return false;
        }else if(q.kind!=FunctionQualifierKind::Noexcept||q.has_operand||q.noexcept_operand||
                 !cursor_array(td,d,f,h,result,which))return false;
        const bool intro=i==0||i==2||i==6;
        if(intro) {
            for(auto* known:cs.endpoints)if(known==f->name)return false;
            cs.endpoints[which]=f->name;
        }else if(cs.endpoints[which]!=f->name)return false;
        ++cs.access;
        return true;
    }

// SPDX-License-Identifier: Apache-2.0
// The formal source can be an array reference, a fixed aggregate,
// a two-parameter owning or text family, or another view. A forward
// declaration establishes a type identity only. Its dependent operations
// remain unresolved and no use of the containing constructor is admitted.
    enum class LoanSource { Buffer, Aggregate, Resizable, Text, Peer };
    static bool loan_fixed(LoanSource source) {
        return source==LoanSource::Buffer||source==LoanSource::Aggregate||source==LoanSource::Peer;
    }
    bool loan_head(const TemplateDecl& td,const FunctionEntity* f,LoanSource source,bool nested) {
        const auto* h=HeadOf(f);
        const auto* s=nested?f->template_parameters:h&&h->parameters&&h->count&&h->parameters[0]?h->parameters[0]->owner:nullptr;
        const auto* c=loan_.primary;
        const auto* owner=nested?c->scope:c->owner;
        if(!s||!td.parameters||!h||!h->ordinal||!h->parameters||h->argument_defaults||
           !sequence_parameters(td,h,owner,source==LoanSource::Resizable?2:1,loan_fixed(source),false,false,
                                IndexKind::Storage,nullptr,c->owner)||
           h->parameters[0]->owner!=s||graph_.names.find(s,c->name)||graph_.names.find(s,loan_.sentinel))return false;
        for(unsigned i=0;i<h->count;++i) {
            const auto* p=h->parameters[i];
            if(!p||p->depth!=unsigned(nested)||!p->name||p->name==loan_.width||
               (nested&&!loan_free_name(p->name)))return false;
        }
        return !loan_fixed(source)||same_type(h->parameters[1]->value_type,loan_.size->value_type);
    }
    static bool loan_fundamental(const TemplateArgument& a,TokenKind k,bool cv=false) {
        return a.type&&!a.pack&&!a.expression&&a.type->specifiers.size==1+unsigned(cv)&&
            selector_empty_declarator(a.type->declarator)&&(!cv||search_word(a.type->specifiers[0],TokenKind::KW_CONST))&&
            search_word(a.type->specifiers[cv],k);
    }
    bool loan_matching(const Expr* e,const TemplateHead* h,bool cv) {
        const auto* n=e&&!e->facts&&!e->adl_only?expected_id(e):nullptr;
        if(!n||n->components.size!=4||!invoke_component(n->last(),2))return false;
        const auto* owner=invoke_namespace(loan_.traits,n->components[2]);
        const auto* slot=owner?graph_.names.find(owner,n->last().identifier):nullptr;
        const auto* b=slot?slot->value:nullptr;
        const auto* u=h->parameters[0];
        if(!b||slot->type||b->declared_in!=owner||b->introduced_by_using||!b->ordinal||b->ordinal>=h->ordinal||
           !borrow_predicates_.contains(b->entity)||!element_namespace(u->owner,n,owner,3,1,h->ordinal)||
           !isolated_at(owner,h->ordinal)||(loan_.compatibility&&loan_.compatibility!=b->entity)||
           (loan_.source&&!same_type(loan_.source,u->type)))return false;
        const auto& args=n->last().arguments;
        if(!(cv?loan_const_type(args[0],u->name):selector_written_type_arg(args[0],u->name))||
           !selector_written_type_arg(args[1],loan_.item->name)||loan_.checks[cv]>=UINT8_MAX)return false;
        loan_.compatibility=b->entity;
        loan_.source=u->type;
        ++loan_.checks[cv];
        return true;
    }
    bool loan_mutable(const Expr* test,const TemplateHead* h,const Identifier* id) {
        const auto* cls=loan_test(extent_negation(bare(test)),h->parameters[0]->owner,id,h->ordinal);
        const auto x=unary_predicates_.find(cls);
        return x!=unary_predicates_.end()&&x->second.kind==UnaryPredicateKind::Const&&x->second.partial;
    }
    bool loan_requires(const Expr* test,const TemplateHead* h,LoanSource source,bool cv,bool deleted) {
        using K=TokenKind;
        const auto* guard=bare(test);
        const auto* u=h->parameters[0];
        if(deleted)return loan_mutable(guard,h,loan_.item->name);
        if(source==LoanSource::Text)
            return loan_test(guard,u->owner,loan_.item->name,h->ordinal,true)&&
                loan_fundamental(expected_id(guard)->components[2].arguments[1],K::KW_CHAR,true);
        const auto* both=iterator_binary(guard,K::OP_LAND);
        if(!both)return false;
        if(source==LoanSource::Resizable) {
            const auto* cond=extent_negation(both->right);
            return loan_matching(both->left,h,cv)&&loan_test(cond,u->owner,u->name,h->ordinal,true)&&
                loan_fundamental(expected_id(cond)->components[2].arguments[1],K::KW_BOOL);
        }
        const auto* sizes=iterator_binary(bare(both->left),K::OP_LOR);
        if(!sizes)return false;
        const auto* n=h->parameters[1]->name;
        if(source==LoanSource::Peer) {
            if(!loan_compare(sizes->right,n,K::OP_EQ,loan_.sentinel))return false;
            sizes=iterator_binary(sizes->left,K::OP_LOR);
        }
        return sizes&&loan_compare(sizes->left,loan_.size->name,K::OP_EQ,loan_.sentinel)&&
            loan_compare(sizes->right,loan_.size->name,K::OP_EQ,n)&&
            loan_matching(both->right,h,cv&&source!=LoanSource::Peer);
    }
    bool loan_fixed_form(const ClassEntity* form,const ClassEntity* primary,const Name* n,
                         const TemplateHead* h,bool guide,bool cv=false) {
        if(!n||n->components.size!=1||n->global||n->typename_keyword||n->dependent_qualifier||
           !sequence_id(n->last(),primary,2)||!record_form_identity(primary,form,guide&&!cv))return false;
        const auto& args=n->last().arguments;
        const auto* t=h->parameters[0];
        const auto* width=h->parameters[1];
        const auto* facts=form->templ;
        const auto* elem=facts->arguments[0];
        if(!(cv?loan_const_type(args[0],t->name):selector_written_type_arg(args[0],t->name))||
           !sequence_value(args[1],width->name)||!checked_type(elem)||elem->cv!=(cv?kConst:0)||
           !same_type(elem->unqualified,t->type)||!value_parameter_identity(facts->arguments[1],width))return false;
        return primary==loan_.primary?loan_request(form,n->last().location,false):extent_use(form,n->last().location);
    }
    bool loan_source_type(const Name* n,const Type* type,const TemplateHead* h,LoanSource source,bool guide) {
        if(!n||n->components.size!=1||n->global||n->typename_keyword||n->dependent_qualifier||
           !checked_type(type)||type->cv||type->kind!=TypeKind::Class)return false;
        const auto* form=ClassOf(type);
        const auto* primary=form&&form->templ?form->templ->pattern:nullptr;
        if(!primary||primary->owner!=loan_.primary->owner||!sequence_id(n->last(),primary,2))return false;
        if(source==LoanSource::Peer)return primary==loan_.primary&&loan_fixed_form(form,primary,n,h,false);
        const auto* s=h->parameters[0]->owner;
        if(!element_lookup(s,primary->owner,primary->name,n->location,h->ordinal))return false;
        const auto* entry=graph_.names.find(primary->owner,primary->name);
        if(!entry||!entry->tag||entry->tag->entity!=primary||entry->tag->introduced_by_using||
           !entry->tag->ordinal||entry->tag->ordinal>=h->ordinal||entry->value||entry->type!=entry->tag)return false;
        if(source==LoanSource::Aggregate) {
            if(!inert_class_templates_.contains(primary)||!extent_readers_.contains(primary)||
               !extent_readers_.at(primary).writable||(loan_.array&&loan_.array!=primary))return false;
            loan_.array=primary;
            return loan_fixed_form(form,primary,n,h,guide);
        }
        if(!forwards_.contains(primary)||primary->templ->head->count!=2||
           !record_form_identity(primary,form,guide&&source!=LoanSource::Text))return false;
        if(source==LoanSource::Text) {
            if((loan_.text&&loan_.text!=primary)||primary==loan_.resizable)return false;
            loan_.text=primary;
            const auto& args=n->last().arguments;
            const auto* actual=form->templ->arguments;
            const auto* ch=actual[0];
            if(!loan_fundamental(args[0],TokenKind::KW_CHAR)||!checked_type(ch)||ch->cv||
               ch->kind!=TypeKind::Fundamental||ch->fundamental!=FundamentalType::Char||
               !selector_written_type_arg(args[1],h->parameters[0]->name)||
               !same_type(actual[1],h->parameters[0]->type))return false;
        }else {
            if((loan_.resizable&&loan_.resizable!=primary)||primary==loan_.text||
               !record_formation(primary,n,form,h,guide,false))return false;
            loan_.resizable=primary;
        }
        return loan_request(form,n->last().location,false);
    }
    static bool loan_unnamed(const Declarator* d) {
        return d&&!d->name&&!d->abstract&&!d->nested&&!d->attributes&&d->pack==PackPosition::None&&
            d->suffixes.empty()&&!d->c_prototype_star&&!d->c_nested_type_attributes;
    }
    bool loan_source(const FunctionEntity* f,LoanSource source,bool cv,bool deleted,bool guide) {
        using K=TokenKind;
        const auto* arg=f->parameters->parameters[0];
        const auto* type=f->type->params[0];
        const bool named=!guide&&!deleted;
        if(!arg||arg->default_argument||arg->explicit_object||arg->specifiers.size!=1+unsigned(cv)||
           !checked_type(type)||type->cv||(cv&&!search_word(arg->specifiers[0],K::KW_CONST)))return false;
        const auto* x=arg->declarator;
        if(source==LoanSource::Buffer) {
            if(!guide)return extent_source(f,HeadOf(f),false)!=nullptr;
            return loan_buffer_guide(f,x,type);
        }
        const bool text=source==LoanSource::Text;
        if(!text) {
            const auto op=deleted?K::OP_LAND:K::OP_AMP;
            if(type->kind!=(deleted?TypeKind::RValueReference:TypeKind::LValueReference)||
               !(named?cast_reference_declarator(x,op,false,false):loan_unnamed(x)&&loan_pointer(x,op)))return false;
        }else if(!(named?iterator_name(x,false):selector_empty_declarator(x)))return false;
        if(named) {
            const auto* id=x->name->last().identifier;
            if(!loan_free_name(id)||graph_.names.find(f->template_parameters,id)||
               !exchange_parameter(f->scope,f->scope->bindings,id,type)||f->scope->bindings->next)return false;
        }
        if(!text) {
            type=type->element;
            if(!checked_type(type)||type->cv!=(cv?kConst:0))return false;
        }
        const auto& spec=arg->specifiers[cv];
        return spec.kind==DeclSpecKind::Name&&loan_source_type(spec.name,type->unqualified,HeadOf(f),source,guide);
    }

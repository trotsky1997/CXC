// SPDX-License-Identifier: Apache-2.0
// A checked declaration of a bounded borrowing view. Pointer provenance
// and lifetimes are obligations of a consumer. Do not grant one here.
    struct BorrowedRange {
        const ClassEntity* primary=nullptr;
        const TemplateParameterEntity *item=nullptr,*size=nullptr;
        const Scope* traits=nullptr;
        const Binding* unqualified=nullptr;
        const Identifier *sentinel=nullptr,*max=nullptr,*ptr=nullptr,*count=nullptr,*ref=nullptr;
        const Identifier *width=nullptr;
        const Identifier *valid=nullptr,*advance=nullptr,*try_slice=nullptr;
        const ClassEntity *dynamic=nullptr,*array=nullptr,*resizable=nullptr,*text=nullptr;
        const Identifier *data=nullptr,*length=nullptr;
        const Entity* compatibility=nullptr;
        const Type* source=nullptr;
        bool complete=false;
        unsigned guides=0,projections=0;
        const Binding* byte=nullptr;
        const Identifier* byte_length=nullptr;
        const Expr* expression=nullptr;
        const TemplateHead* expression_head=nullptr;
        unsigned checks[2]={};
        std::unordered_set<const FunctionEntity*> methods;
        struct Request { unsigned remaining=0,keys=0; };
        std::unordered_map<const ClassEntity*,Request> requests;
    } loan_;
    bool borrowed_family(const ClassEntity* c) const {
        return loan_.primary&&c&&(c==loan_.primary||(c->templ&&c->templ->pattern==loan_.primary));
    }
    bool loan_sentinel(const ClassEntity* c,const Expr* init) {
        const auto* h=c->templ->head;
        const auto* id=expected_id(init);
        if(!id||!plain_name(id)||id->qualified()||init->facts||init->adl_only||
           !h->ordinal||!h->default_scopes||h->default_scopes[1]!=c->templ->definition_parameters||
           NativeStrictTemplateAudit::default_point(analyzer_,h,1)||
           !element_lookup(c->scope,c->owner,id->last().identifier,id->location,h->ordinal))return false;
        const auto* e=graph_.names.find(c->owner,id->last().identifier);
        const auto* b=e?e->value:nullptr;
        if(!b||e->type||e->functions||b->introduced_by_using||b->hidden||b->invisible||
           b->declared_in!=c->owner||!b->ordinal||b->ordinal>=h->ordinal||!extent_markers_.contains(b->entity)||
           !same_type(b->type->unqualified,loan_.size->value_type))return false;
        loan_.sentinel=b->name;
        return true;
    }
    static bool loan_sizeof(const Expr* e,const Identifier* type) {
        if(!e||e->facts||e->kind!=ExprKind::Sizeof)return false;
        const auto& x=static_cast<const SizeofExpr&>(*e);
        return !x.operand&&expected_param_name(invocation_name(x.type),type);
    }
    bool loan_field(const Decl* d,unsigned i) {
        using K=TokenKind;
        if(!d||d->kind!=DeclKind::Simple)return false;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        const bool fixed=i==4||i==18;
        if(s.attributes||s.decomposition||s.declarators.size!=1||s.specifiers.size!=(fixed?3u:1u))return false;
        const auto& x=s.declarators[0];
        const auto* b=x.declared;
        const auto* c=loan_.primary;
        const auto* a=x.declarator;
        const auto* init=x.initializer;
        if(!b||!binding_identity(b)||b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
           !b->name||b->declared_in!=c->scope||b->hidden||b->invisible||b->introduced_by_using||
           b->access!=(i==18?Access::Public:Access::Private)||!a||!expected_param_name(a->name,b->name)||
           !init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||!init->expression)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* e=graph_.names.find(c->scope,b->name);
        if(!e||e->value!=b||e->type||e->functions||v->owner!=c->scope||v->name!=b->name||
           !same_type(b->type,v->type)||v->is_static!=fixed||v->is_constexpr!=fixed||v->is_constinit||
           v->is_mutable||v->is_thread_local||v->bit_field||v->constructor||v->alignment_request||
           v->is_extern||v->structured_binding||!checked_type(b->type)||b->type->cv!=(fixed?kConst:0))return false;
        const auto* value=init->expression;
        if(i!=6&&(!search_scalar_declarator(a)||!same_type(b->type->unqualified,loan_.size->value_type)||
           !view_named(s.specifiers[fixed?2:0],loan_.width)))return false;
        if(fixed) {
            if(!search_word(s.specifiers[0],K::KW_STATIC)||!search_word(s.specifiers[1],K::KW_CONSTEXPR))return false;
            if(i==18)return iterator_id(value,loan_.size->name);
            const auto* pair=iterator_binary(value,K::OP_DIV);
            if(!pair||!loan_sizeof(pair->right,loan_.item->name)||!pair->left||
               pair->left->kind!=ExprKind::Cast||pair->left->facts)return false;
            const auto& cast=static_cast<const CastExpr&>(*pair->left);
            if(cast.cast!=K::KW_STATIC_CAST||!expected_param_name(transform_name(cast.type),loan_.width)||
               !iterator_literal(cast.operand,"9223372036854775807L"))return false;
            loan_.max=b->name;
            return true;
        }
        const auto* m=i==6?c->members:c->last_member;
        if(!m||m->variable!=v||m->access!=Access::Private||m->bit_field||m->packed||
           m->overlapping||m->offset||m->ordinal!=i-6)return false;
        if(i==6) {
            if(!view_named(s.specifiers[0],loan_.item->name)||!cast_reference_declarator(a,K::OP_STAR,false,false)||
               b->type->kind!=TypeKind::Pointer||!same_type(b->type->element,loan_.item->type)||
               !view_keyword(value,K::KW_NULLPTR))return false;
            loan_.ptr=b->name;
        }else {
            if(!iterator_literal(value,"0"))return false;
            loan_.count=b->name;
        }
        return true;
    }
    bool loan_cv(const Name* n,const Scope* from,unsigned ordinal) {
        if(!element_namespace(from,n,loan_.traits,2,1,ordinal)||!invoke_component(n->last(),1)||
           !selector_written_type_arg(n->last().arguments[0],loan_.item->name))return false;
        const auto* e=graph_.names.find(loan_.traits,n->last().identifier);
        const auto* b=e?e->type:nullptr;
        if(!b||e->value||b->introduced_by_using||!b->ordinal||b->ordinal>=ordinal||b->declared_in!=loan_.traits||
           !b->entity||b->entity->kind!=EntityKind::AliasTemplate)return false;
        const auto it=transform_forward_aliases_.find(b);
        if(it==transform_forward_aliases_.end())return false;
        const auto comp=cv_compositions_.find(it->second);
        if(comp==cv_compositions_.end()||comp->second.ref_first||!transform_mask(comp->second.inner,transform_volatile)||
           !transform_mask(comp->second.outer,transform_const)||(loan_.unqualified&&loan_.unqualified!=b))return false;
        loan_.unqualified=b;
        return true;
    }
    const ClassEntity* loan_test(const Expr* e,const Scope* from,const Identifier* first,
                                 unsigned ordinal,bool same=false) {
        const auto* n=e&&!e->facts&&!e->adl_only?expected_id(e):nullptr;
        if(!element_namespace(from,n,loan_.traits,2,2,ordinal)||!invoke_component(n->components[2],1+same)||
           !invoke_component(n->last(),0))return nullptr;
        const auto& part=n->components[2];
        const auto* entry=graph_.names.find(loan_.traits,part.identifier);
        const auto* b=entry?entry->tag:nullptr;
        if(!b||entry->type!=b||entry->value||!IsClassTemplate(b)||!b->entity||b->entity->kind!=EntityKind::Class||
           !b->ordinal||b->ordinal>=ordinal||!selector_written_type_arg(part.arguments[0],first))return nullptr;
        const auto* cls=static_cast<const ClassEntity*>(b->entity);
        if(!invoke_tag(cls,loan_.traits,part)||n->last().identifier!=imported_shape_member(cls))return nullptr;
        if(same&&(!same_type_patterns_.contains(cls)||!same_type_patterns_.at(cls).partial))return nullptr;
        return cls;
    }
    bool loan_assertions(const ClassSpecifier& w) {
        using K=TokenKind;
        const auto& m=w.members;
        const auto* c=loan_.primary;
        const auto* t=loan_.item->name;
        const auto* n=loan_.size->name;
        const auto ordinal=c->templ->definition_ordinal;
        const auto* ref=extent_negation(alloc_condition(m[0]));
        const auto* id=expected_id(ref);
        if(!id||id->components.size!=4)return false;
        loan_.traits=invoke_namespace(invoke_namespace(graph_.global,id->components[0]),id->components[1]);
        if(!loan_.traits||!isolated_at(loan_.traits,ordinal)||
           !reference_or_patterns_.contains(loan_test(ref,c->scope,t,ordinal)))return false;
        const auto* construct=iterator_binary(alloc_condition(m[2]),K::OP_LAND);
        if(!construct)return false;
        const auto* object=invoke_trait(construct->left,GnuTrait::IsObject,1);
        const auto* destruction=invoke_trait(construct->right,GnuTrait::IsNothrowDestructible,1);
        if(!object||!destruction||!expected_param_name(invocation_name(object->types[0]),t)||
           !loan_cv(transform_name(destruction->types[0]),c->scope,ordinal))return false;
        const auto* clean=alloc_condition(m[1]);
        if(!loan_test(clean,c->scope,t,ordinal,true))return false;
        const auto& rhs=expected_id(clean)->components[2].arguments[1];
        const auto* removal=rhs.type?transform_name(rhs.type):nullptr;
        if(rhs.pack||rhs.expression||!removal||!removal->typename_keyword||removal->global||
           removal->components.size!=4||removal->components[0].identifier!=id->components[0].identifier||
           removal->components[1].identifier!=id->components[1].identifier||
           !invoke_component(removal->components[0],0)||!invoke_component(removal->components[1],0)||
           !invoke_component(removal->components[2],1)||!invoke_component(removal->last(),0)||
           !selector_written_type_arg(removal->components[2].arguments[0],t))return false;
        const auto* cv=cv_compositions_.at(transform_forward_aliases_.at(loan_.unqualified)).inner;
        if(!invoke_tag(cv,loan_.traits,removal->components[2])||!cv->scope||
           !cv->scope->bindings||cv->scope->bindings->name!=removal->last().identifier)return false;
        const auto* test=iterator_binary(alloc_condition(m[3]),K::OP_LE);
        if(!test||!test->left||test->left->facts||test->left->kind!=ExprKind::TypeTrait||
           !iterator_literal(test->right,"16"))return false;
        const auto& align=static_cast<const TypeTraitExpr&>(*test->left);
        if(align.keyword!=K::KW_ALIGNOF||align.operand||!expected_param_name(invocation_name(align.type),t))return false;
        const auto* width=iterator_binary(alloc_condition(m[5]),K::OP_LOR);
        const auto* first=width?iterator_binary(width->left,K::OP_EQ):nullptr;
        const auto* last=width?iterator_binary(width->right,K::OP_LE):nullptr;
        return first&&last&&iterator_id(first->left,n)&&iterator_id(first->right,loan_.sentinel)&&
            iterator_id(last->left,n)&&iterator_id(last->right,loan_.max);
    }
    bool loan_aliases(const ClassSpecifier& w) {
        const auto* c=loan_.primary;
        ExtentRecord r{c,loan_.item,loan_.size,nullptr,{},{}};
        using R=ExtentRecord;
        const R::Form forms[]={R::Value,R::Value,R::Size,R::Difference,R::Pointer,R::Reference,R::Pointer};
        for(unsigned i=0;i<7;++i) {
            const auto* d=w.members[11+i];
            if(d->kind!=DeclKind::Alias)return false;
            const auto& a=static_cast<const AliasDecl&>(*d);
            if(i==1) {
                if(!iterator_alias_binding(c,a.declared,a.name)||a.attributes||
                   !loan_cv(transform_name(a.type),c->scope,a.declared->ordinal)||
                   !same_type(a.declared->type,extent_alias(loan_.unqualified,c->templ->head)))return false;
            }else if(!extent_alias(r,a)||r.aliases.at(a.name)!=forms[i])return false;
            if(i==5)loan_.ref=a.name;
        }
        return true;
    }
#include "sema/native_strict_borrowed_guards.inc"
#include "sema/native_strict_borrowed_methods.inc"
#include "sema/native_strict_borrowed_sources.inc"
#include "sema/native_strict_borrowed_constructors.inc"
#include "sema/native_strict_borrowed_guides.inc"
#include "sema/native_strict_borrowed_projections.inc"
#include "sema/native_strict_borrowed_audit.inc"
    bool borrowed_range(const TemplateDecl& td,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !td.declaration||!td.parameters||extent_markers_.empty()||borrow_predicates_.empty())return false;
        if(loan_.primary) {
            if(!loan_.complete||loan_.primary->owner!=owner)return false;
            if(td.declaration->kind==DeclKind::DeductionGuide)return loan_guide(td,owner);
            if(td.declaration->kind==DeclKind::Function)return loan_bytes(td,owner);
            return false;
        }
        if(td.declaration->kind!=DeclKind::Class||td.kind!=DeclKind::Template||TemplateConstraint(td)||
           td.parameters->parameters.size!=2||!td.parameters->parameters[1])return false;
        const auto& spec=static_cast<const ClassDecl&>(*td.declaration).specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        const auto* init=td.parameters->parameters[1]->default_value;
        if(!w||!init||w->members.size!=47)return false;
        // The grammar is closed. Private bounds, state and arithmetic
        // guards precede a public family of aliases, constructors and
        // accessors. Every slot is checked before accepting the pattern.
        const auto* c=inert_record_primary(td,owner,w,2,false,TokenKind::KW_CLASS,true,init);
        if(!c||c->empty||!c->user_declared_constructor||!c->not_aggregate||c->member_count!=2||
           !c->members||c->members->next!=c->last_member||!c->last_member||c->last_member->next)return false;
        for(const auto* d:w->members)if(!d||!step(d->location))return false;
        loan_.primary=c;
        loan_.item=c->templ->head->parameters[0];
        loan_.size=c->templ->head->parameters[1];
        loan_.width=td.parameters->parameters[1]->specifiers[0].name->last().identifier;
        if(!loan_sentinel(c,init))return false;
        if(!loan_field(w->members[4],4))return false;
        if(!loan_assertions(*w))return false;
        if(!loan_field(w->members[6],6)||!loan_field(w->members[7],7))return false;
        if(w->members[10]->kind!=DeclKind::Access||static_cast<const AccessDecl*>(w->members[10])->access!=TokenKind::KW_PUBLIC||
           !loan_aliases(*w)||!loan_field(w->members[18],18))return false;
        if(!loan_methods(*w))return false;
        for(unsigned i=19;i<32;++i)
            if(!loan_ctor(w->members[i],i))return false;
        if(!loan_.array||!loan_.resizable||!loan_.text||!loan_.dynamic||
           !loan_.compatibility||loan_.checks[0]!=4||loan_.checks[1]!=2)return false;
        loan_.complete=true;
        ++out_.lookup_identity_checks;
        return true;
    }

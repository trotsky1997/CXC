// SPDX-License-Identifier: Apache-2.0
// Common pointer range endpoints. A checked pair consists of an array
// overload, a dependent lvalue member projection and its decltype alias.
// Neither overload may be selected, even in an unevaluated expression.
    struct EndpointFamily {
        const Scope *owner=nullptr,*detail=nullptr;
        const FunctionEntity* operations[4]={};
        const AliasTemplateEntity* projections[2]={};
        unsigned phase=0;
        const ConceptEntity* rules[12]={};
        const VariableEntity *permit=nullptr,*text=nullptr;
        const AliasTemplateEntity* types[5]={};
        const Type* placeholders[5]={};
        const ClassEntity* objects[4]={};
        const VariableEntity* values[4]={};
        struct Request {
            const Entity* primary;
            const Type *first,*second;
            unsigned repeats=0;
        };
        std::unordered_map<const Entity*,Request> requests;
        std::unordered_set<const FunctionEntity*> methods;
    } access_;
    bool access_demand(const Entity* e) const {
        if(access_.methods.empty()||!e||e->kind!=EntityKind::Function)return false;
        const auto* f=static_cast<const FunctionEntity*>(e);
        return access_.methods.contains(f)||access_.methods.contains(f->primary)||access_.methods.contains(PatternOf(f));
    }
    static const Expr* endpoint_decltype(const Type* type,const TypeId* syntax,const Scope*& scope) {
        if(!type||type->cv||type->kind!=TypeKind::TemplateParameter||!type->entity||
           type->entity->kind!=EntityKind::TemplateParameter||!syntax||syntax->specifiers.size!=1||
           !selector_empty_declarator(syntax->declarator)||syntax->specifiers[0].kind!=DeclSpecKind::Decltype)
            return nullptr;
        const auto* p=static_cast<const TemplateParameterEntity*>(type->entity);
        if(!p->expression||p->expression!=syntax->specifiers[0].operand||!p->expression_scope||
           p->canonical!=p||p->non_type||p->template_template||p->pack||p->pending||p->qualifier)return nullptr;
        scope=p->expression_scope;
        return p->expression;
    }
    static const Expr* endpoint_noexcept(const Expr* e) {
        if(!e||e->kind!=ExprKind::TypeTrait||e->facts)return nullptr;
        const auto& x=static_cast<const TypeTraitExpr&>(*e);
        return x.keyword==TokenKind::KW_NOEXCEPT&&!x.type?x.operand:nullptr;
    }
    const Identifier* endpoint_member(unsigned i) {
        // The two checked operations of the bounded view are respectively
        // the stored pointer and the same pointer offset by its extent.
        const auto* w=loan_.primary->templ->definition;
        if(!w||i>1||w->members.size<=36+i)return nullptr;
        const auto* d=w->members[36+i];
        if(!d||d->kind!=DeclKind::Function)return nullptr;
        const auto* f=function(static_cast<const FunctionDecl*>(d)->declared);
        return f&&loan_.methods.contains(f)?f->name:nullptr;
    }
    bool endpoint_array(const TemplateDecl& t,const FunctionDecl& d,const FunctionEntity* f,
                        const TemplateHead* h,const Expr* result,bool finish) {
        using K=TokenKind;
        const auto* type=f->type->element;
        const auto& spec=d.declarator->suffixes[0].qualifiers[0];
        if(!sequence_parameters(t,h,f->owner,1,true,false,false,IndexKind::Storage,nullptr,loan_.primary->owner)||
           !same_type(h->parameters[1]->value_type,loan_.size->value_type)||!f->nothrow||f->noexcept_pending||
           f->templ->trailing_result||spec.has_operand||spec.noexcept_operand||
           !cast_reference_declarator(d.declarator,K::OP_STAR,false,true)||
           !view_named(d.specifiers[1],h->parameters[0]->name)||
           type->kind!=TypeKind::Pointer||!same_type(type->element,h->parameters[0]->type))return false;
        const auto* source=extent_source(f,h,false);
        if(!source)return false;
        if(!finish)return iterator_id(result,source);
        const auto* sum=iterator_binary(result,K::OP_PLUS);
        return sum&&iterator_id(sum->left,source)&&iterator_id(sum->right,h->parameters[1]->name);
    }
    bool endpoint_member_overload(const TemplateDecl& td,const FunctionDecl& d,const FunctionEntity* f,
                                  const TemplateHead* h,const Expr* result,unsigned i) {
        using K=TokenKind;
        const auto* m=endpoint_member(i);
        const auto* x=f->parameters->parameters[0];
        if(!m||access_.operations[i]->name!=f->name||!probe_head(td,h,f->template_parameters,f->owner)||
           !iterator_name(d.declarator,true)||!search_word(d.specifiers[1],K::KW_AUTO)||f->nothrow||
           !f->noexcept_pending||!f->templ->trailing_result||!x||x->explicit_object||x->default_argument||
           x->specifiers.size!=1||!view_named(x->specifiers[0],h->parameters[0]->name)||
           !cast_reference_declarator(x->declarator,K::OP_AMP,false,false))return false;
        const auto* id=x->declarator->name->last().identifier;
        const auto* type=f->type->params[0];
        if(type->kind!=TypeKind::LValueReference||type->cv||!same_type(type->element,h->parameters[0]->type)||
           !exchange_parameter(f->scope,f->scope->bindings,id,type)||graph_.names.find(f->template_parameters,id)||
           !loan_read(result,id,m))return false;
        const auto& q=d.declarator->suffixes[0].qualifiers;
        const auto* cond=q[0].noexcept_operand;
        if(!q[0].has_operand||!NativeStrictTemplateAudit::pending_exception(analyzer_,f,cond)||
           !loan_read(endpoint_noexcept(cond),id,m)||q[1].kind!=FunctionQualifierKind::TrailingReturn)return false;
        const Scope* proto=nullptr;
        const auto* e=endpoint_decltype(f->type->element,q[1].trailing,proto);
        return loan_read(e,id,m)&&proto&&proto->parent==f->template_parameters&&!proto->directives&&
            exchange_parameter(proto,proto->bindings,id,type)&&!proto->bindings->next;
    }
    bool endpoint(const TemplateDecl& t,const FunctionDecl& d,const FunctionEntity* f) {
        const auto i=access_.phase;
        const auto* owner=f->owner;
        if(i>=4||!loan_.complete||!views_.pattern||!owner->parent||owner->parent->kind!=ScopeKind::Namespace||
           owner->parent->parent!=loan_.primary->owner||(i&&owner!=access_.detail)||t.kind!=DeclKind::Template||
           TemplateConstraint(t)||f->is_operator||f->contracts||f->default_arguments||f->odr_use_observations||
           !f->exception_spec||!f->template_parameters||!f->scope||f->scope->parent!=f->template_parameters||
           f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||f->scope->directives||
           !f->scope->bindings||f->scope->bindings->next||!f->scope->bindings->dependent||!f->templ||
           f->templ->definition_type||!f->definition_ordinal||f->definition_ordinal!=d.declared->ordinal||
           !isolated_at(owner,f->definition_ordinal)||!isolated_at(loan_.primary->owner,f->definition_ordinal)||
           !step(t.location))return false;
        const auto* h=HeadOf(f);
        const auto* type=f->type;
        const auto* x=d.declarator;
        if(!h||!h->ordinal||!h->count||!h->parameters||!h->parameters[0]||
           h->parameters[0]->owner!=f->template_parameters||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           !type||type->kind!=TypeKind::Function||type->cv||type->function_cv||type->variadic||
           type->target!=target_model::Target::Linux||type->param_count!=1||!type->params||
           !checked_type(type->params[0])||!checked_type(type->element)||type->element->cv||!x||d.attributes||
           x->suffixes.size!=1||!expected_param_name(x->name,f->name)||d.specifiers.size!=2||
           !search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR))return false;
        const auto& s=x->suffixes[0];
        const auto* block=f->scope->children;
        if(s.kind!=DeclaratorSuffixKind::Function||s.qualifiers.size!=1+unsigned(i>=2)||
           s.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||!f->parameters||s.parameters!=f->parameters||
           f->parameters->has_defaults||f->parameters->ellipsis||f->parameters->parameters.size!=1||
           !block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->next_sibling||
           block->bindings||block->children||block->directives||f->body!=&d.body||d.body.try_block||
           d.body.ctor_initializer||d.body.reserved_call||!d.body.body||d.body.body->items.size!=1)return false;
        const auto* r=inert_return(d.body.body->items[0]);
        if(!r||r->facts||(i==1&&f->name==access_.operations[0]->name))return false;
        if(i<2?!endpoint_array(t,d,f,h,r,i==1):!endpoint_member_overload(t,d,f,h,r,i-2))return false;
        access_.owner=owner->parent;
        access_.detail=owner;
        access_.operations[i]=f;
        ++access_.phase;
        ++out_.lookup_identity_checks;
        return access_.methods.insert(f).second;
    }
    bool endpoint_qualified(const Name* n,const Scope* lexical,const Scope* ns,unsigned limit,unsigned argc) {
        return n&&!n->global&&!n->typename_keyword&&!n->dependent_qualifier&&n->components.size==2&&
            invoke_component(n->last(),argc)&&invoke_namespace(ns->parent,n->components[0],limit)==ns&&
            isolated_at(ns,limit)&&element_lookup(lexical,ns->parent,n->components[0].identifier,n->location,limit);
    }
    const TypeId* endpoint_operand(const Expr* e,const Scope* lexical,unsigned limit) {
        const auto* call=loan_call(e,0);
        const auto* n=call?expected_id(call->callee):nullptr;
        const auto* home=loan_.primary->owner;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !invoke_component(n->last(),1)||!isolated_at(home,limit)||invoke_probes_.size()!=1||
           !element_lookup(lexical,home,n->last().identifier,n->location,limit))return nullptr;
        const auto* slot=graph_.names.find(home,n->last().identifier);
        const auto* b=slot&&slot->functions&&!slot->functions->next?slot->functions->binding:nullptr;
        const auto* f=function(b);
        const auto& arg=n->last().arguments[0];
        return f&&invoke_probes_.contains(f)&&b->introduced_by_using&&b->declared_in==home&&b->ordinal&&
            b->ordinal<=limit&&!b->hidden&&!b->invisible&&!slot->type&&same_type(b->type,f->type)&&
            !arg.expression&&!arg.pack?arg.type:nullptr;
    }
    static bool endpoint_ref(const TypeId* t,const Identifier* arg) {
        return t&&t->specifiers.size==1&&view_named(t->specifiers[0],arg)&&
            cast_reference_declarator(t->declarator,TokenKind::OP_AMP,true,false);
    }
    const Expr* endpoint_argument(const Expr* e,const Scope* lexical,unsigned limit,unsigned side) {
        const auto* call=loan_call(e,1);
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!endpoint_qualified(n,lexical,access_.detail,limit,0)||
           access_.operations[side]->definition_ordinal>=limit||access_.operations[side+2]->definition_ordinal>=limit||
           n->last().identifier!=access_.operations[side]->name)return nullptr;
        return call->arguments[0];
    }
    const AliasTemplateEntity* endpoint_alias(const AliasDecl& d,const Scope* owner,unsigned count=1) {
        const auto* b=d.declared;
        if(!b||d.attributes||!d.name||b->kind!=BindingKind::TypeAlias||b->name!=d.name||b->declared_in!=owner||
           b->introduced_by_using||b->aligned_alias||!b->hidden||b->invisible||!b->entity||
           b->entity->kind!=EntityKind::AliasTemplate||b->entity->owner!=owner||b->entity->name!=d.name||
           !b->ordinal||!isolated_at(owner,b->ordinal)||!same_type(b->type,b->entity->type))return nullptr;
        const auto* entry=graph_.names.find(owner,d.name);
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        const auto* h=alias->head;
        return entry&&entry->type==b&&!entry->value&&!entry->tag&&!entry->functions&&h&&h->parameters&&
            h->count==count&&h->ordinal&&h->ordinal<b->ordinal&&h->parameters[0]&&!alias->discarded&&
            h->target==TemplateTarget::Type&&h->alias_requests!=UINT8_MAX?alias:nullptr;
    }
    bool endpoint_projection(const TemplateDecl& td,const Scope* owner) {
        const unsigned side=access_.phase-4;
        const auto& d=static_cast<const AliasDecl&>(*td.declaration);
        const auto* a=endpoint_alias(d,owner);
        if(side>1||!a||a->stand_in)return false;
        const auto* h=a->head;
        const auto* p=h->parameters[0];
        const Scope* scope=nullptr;
        const auto* e=endpoint_decltype(a->type,d.type,scope);
        if(!e||scope!=p->owner||!probe_head(td,h,scope,owner))return false;
        const auto* arg=endpoint_argument(e,scope,h->ordinal,side);
        if(!endpoint_ref(endpoint_operand(arg,scope,h->ordinal),p->name))return false;
        access_.projections[side]=a;
        ++out_.lookup_identity_checks;
        ++access_.phase;
        return true;
    }
#include "sema/native_strict_common_range_facts.inc"
#include "sema/native_strict_common_range_alias.inc"
#include "sema/native_strict_common_range_queries.inc"
#include "sema/native_strict_common_range_rules.inc"
#include "sema/native_strict_common_range_object.inc"
#include "sema/native_strict_common_range_body.inc"
#include "sema/native_strict_common_range_permit.inc"
    bool access_declaration(const TemplateDecl& td,const Scope* owner) {
        if(access_.phase<4||!td.declaration||!td.parameters||td.kind!=DeclKind::Template||
           summaries_||allocation_role_||unexpected_enrolled_||expected_provider_witness_||analyzer_.c_source())return false;
        if(access_.phase<6&&owner==access_.detail&&td.declaration->kind==DeclKind::Alias)
            return endpoint_projection(td,owner);
        if(access_.phase>=7&&access_.phase<=9&&owner==access_.owner&&td.declaration->kind==DeclKind::Simple)
            return access_policy(td);
        if(access_.phase>=12&&access_.phase<=16&&owner==access_.owner&&td.declaration->kind==DeclKind::Alias)
            return access_alias(td);
        if(access_.phase>=6&&td.declaration->kind==DeclKind::Concept)return access_concept(td,owner);
        return false;
    }
    bool access_finish() {
        for(const auto* f:access_.methods)
            if(!step(f->definition_location-1)||f->used||f->definition_demanded||f->odr_use_observations||
               f->demand_node||f->demands||f->last_demand||f->demand_mark||f->instantiated||
               definitions_.contains(f)||template_patterns_.contains(f))return false;
        if(!access_.phase)return true;
        if((access_.phase!=6&&access_.phase!=34)||!algorithm_finish())return false;
        if(access_.phase==34) {
            const unsigned claims[]={11,2,alg_.next?4u:2u,0,1};
            for(unsigned i=0;i<5;++i)if(!access_.types[i]||access_.types[i]->head->alias_requests!=claims[i])
                return false;
            for(const auto* v:access_.values) {
                if(!v)return false;
                out_.inline_tags.push_back(v);
                ++out_.constant_value_checks;
            }
        }
        if(!algorithm_tags())return false;
        for(unsigned side=0;side<2;++side) {
            const auto* array=access_.operations[side];
            const auto* member=access_.operations[side+2];
            const auto* slot=graph_.names.find(access_.detail,array->name);
            const auto* list=slot?slot->functions:nullptr;
            unsigned mask=0;
            if(!list||slot->tag||slot->type||!list->next||list->next->next)return false;
            for(;list;list=list->next) {
                const auto* b=list->binding;
                const auto* f=function(b);
                if(!f||f->owner!=access_.detail||b->introduced_by_using||b->hidden||b->invisible||
                   b->ordinal!=f->definition_ordinal||!same_type(f->type,b->type))return false;
                mask|=f==array?1u:f==member?2u:0u;
            }
            const unsigned projections=access_.phase==6?0:alg_.next?(side?3:8):side?2:4;
            if(mask!=3||access_.projections[side]->head->alias_requests!=projections)return false;
        }
        return true;
    }

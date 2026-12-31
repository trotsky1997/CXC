// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "sema/analyzer.h"
#include "sema/conversions.h"
#include "sema/expression_facts.h"
#include "sema/entity_records.h"
#include "sema/semantic_graph.h"
#include "sema/vtable_records.h"
#include "syntax/ast.h"
#include <unordered_map>
#include <vector>

namespace sema::strict_interface {
using namespace syntax;
// Declaration-only interfaces and literal-only leaf observers are not constructible records in the Strict value
// domain. Check their actual member bindings, override chain and language
// types. No layout, virtual dispatch, constructor or handler is authorized.
template<class Source>
class Declarations {
    Source& s;
    struct Record {
        const ClassEntity* type=nullptr;
        const FunctionEntity* create=nullptr;
        const FunctionEntity* message=nullptr;
        const FunctionEntity* sized=nullptr;
        const Binding* adapter=nullptr;
        const FunctionEntity* destroy=nullptr;
        const FunctionEntity* observe=nullptr;
    };
    std::unordered_map<const ClassEntity*,Record> seen_;
    const FunctionEntity* later_=nullptr;
    unsigned later_count_=0;
    const FunctionEntity* delete_provider_=nullptr;
    const ClassEntity* deletion_root_=nullptr;
    bool deletion_observed_=false;
    // Distinct inline definitions can use different interface members
    // under one analysis epoch. Keep each use until its owner closes.
    std::unordered_map<const FunctionEntity*,uint32_t> materialized_;
    std::vector<const FunctionEntity*> messages_;
    void note_demand(const FunctionEntity* f,uint32_t loc) {
        if(!invoked(f))return;
        materialized_.emplace(f,loc);
    }
    static bool token(const DeclSpecifier& sp,TokenKind k) {
        return sp.kind==DeclSpecKind::Keyword&&sp.keyword==k&&!sp.operand;
    }
    static bool access(const Decl* d) {
        return d&&d->kind==DeclKind::Access&&static_cast<const AccessDecl*>(d)->access==TokenKind::KW_PUBLIC;
    }
    static bool invoked(const FunctionEntity* f) {
        return f&&(f->used||f->definition_demanded||f->demand_mark||f->demand_node||f->demands||f->last_demand);
    }
    bool function_type(const FunctionEntity* f,unsigned n,bool cv) {
        const auto* t=f->type;const auto* sig=f->signature;
        if(!s.checked_type(t)||!s.checked_type(sig)||t->kind!=TypeKind::Function||
           sig->kind!=TypeKind::Function||t->target!=target_model::Target::Linux||t->target!=sig->target||
           t->cv||sig->cv||t->variadic||sig->variadic||t->ref!=sig->ref||t->function_cv!=(cv?kConst:0)||
           t->function_cv!=sig->function_cv||t->param_count!=n||sig->param_count!=n||
           !s.checked_type(t->element)||!s.checked_type(sig->element)||!IsVoid(sig->element)||
           (n&&(!t->params||!sig->params)))return false;
        for(unsigned i=0;i<n;++i)if(!s.same_type(t->params[i],sig->params[i]))return false;
        return true;
    }
    bool signature(const ClassEntity* c,const Binding* b,const FunctionEntity* f,const Declarator* w,
                   unsigned n,bool cv,bool nt,bool over,bool priv=false,bool later=false,bool literal=false) {
        if(!b||!f||b->kind!=BindingKind::Function||b->access!=(priv?Access::Private:Access::Public)||
           b->introduced_by_using||b->hidden||b->invisible||b->declared_in!=c->scope||!s.binding_identity(b)||
           f->owner!=c->scope||!f->has_implicit_object()||!f->name||f->name!=b->name||
           f->templated||f->explicit_object||f->is_static||f->deleted||f->pure||f->is_final||
           f->implicit||f->instantiated||f->is_consteval||f->is_constexpr||f->templ||f->template_parameters||
           f->constraint_predicate||f->contracts||f->conversion||f->inherited||
           ((f->inits||f->init_count)&&!f->defaulted&&!later)||
           f->primary||f->default_arguments||(!later&&(f->delegation||f->delegate||(!literal&&(f->scope||f->definition_location))))||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||(!later&&!literal&&f->body)||
           f->instantiation!=FactState::NotStarted||f->unanalyzed_body||!s.explicit_abi_supported(f)||
           f->builtin!=BuiltinFunction::None||f->internal_linkage||f->c_linkage||f->overrides_other_base||
           f->noexcept_pending||f->exception_spec!=nt||f->nothrow!=nt||s.graph_.throw_specification(f)||
           f->is_override!=over||!function_type(f,n,cv)||!w||w->nested||w->attributes||w->abstract||
           w->c_prototype_star||w->c_nested_type_attributes||w->pack!=PackPosition::None||
           w->suffixes.size!=1||!w->name||w->name->components.size!=1||w->name->global||
           w->name->typename_keyword||w->name->dependent_qualifier||
           w->name->last().has_arguments||w->name->last().template_keyword)return false;
        const auto& suffix=w->suffixes[0];
        const auto* params=suffix.parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||!params||(!later&&params!=f->parameters)||
           params->has_defaults||params->ellipsis||params->parameters.size!=n||
           suffix.qualifiers.size!=unsigned(cv)+unsigned(nt)+unsigned(over))return false;
        const auto& q=suffix.qualifiers;
        if(cv&&(q[0].kind!=FunctionQualifierKind::Cv||q[0].token!=TokenKind::KW_CONST))return false;
        if(nt&&(q[cv].kind!=FunctionQualifierKind::Noexcept||q[cv].noexcept_operand||q[cv].has_operand))return false;
        if(over&&(q[cv+nt].kind!=FunctionQualifierKind::Virt||!q[cv+nt].virt))return false;
        const auto* entry=s.graph_.names.find(c->scope,b->name);
        bool found=false;
        for(const auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            if(!s.step(w->name->location))return false;
            if(s.function(node->binding)!=f)continue;
            if(found)return false;
            const auto* visible=node->binding;
            if(visible!=b&&(!later||visible->ordinal!=b->ordinal||visible->name!=b->name||
               visible->declared_in!=c->scope||visible->access!=b->access||visible->kind!=b->kind||
               visible->hidden||visible->invisible||visible->introduced_by_using||!s.binding_identity(visible)))
                return false;
            found=true;
        }
        // A later out-of-line definition may replace the entity's
        // parameter names. Bind the original declaration separately and
        // withhold acceptance until a body proof exists.
        if(later) {
            if(!f->defined||!f->body||!f->scope||f->scope->entity!=f||
               !f->definition_location||f->definition_ordinal<=b->ordinal)return false;
            if(!later_)later_=f;
            ++later_count_;
        }
        note_demand(f,w->name->location);
        return found;
    }
    bool special_name(const SpecialMemberDecl& d,const ClassEntity* c,bool ctor) {
        const auto* name=d.name;
        return !d.attributes&&!d.definition&&d.declarator&&d.declarator->pointers.empty()&&
            name&&d.declarator->name==name&&name->components.size==1&&
            name->last().kind==(ctor?NameComponentKind::Identifier:NameComponentKind::Destructor)&&
            (ctor||!name->last().destructor_decltype)&&name->last().identifier==c->name;
    }
    bool default_constructor(Record& r,const Decl* decl,const Record* base) {
        const auto* c=r.type;
        if(!decl||decl->kind!=DeclKind::SpecialMember)return false;
        const auto& d=static_cast<const SpecialMemberDecl&>(*decl);
        const auto* f=s.function(d.declared);
        const auto* init=d.initializer;
        if(!f||f->init_count>1)return false;
        if(f->init_count) {
            if(!base||!base->create||!f->inits)return false;
            const auto& op=f->inits[0];
            if(op.base!=c->bases||op.constructor!=base->create||op.member||op.mem_initializer||
               op.default_initializer||op.forwards||op.designated||op.inner_count||op.inner||op.parameter_copy)
                return false;
        }else if(f->inits&&base)return false;
        r.create=f;
        return signature(c,d.declared,f,d.declarator,0,false,true,false)&&special_name(d,c,true)&&
            d.specifiers.empty()&&init&&init->kind==InitializerKind::Default&&!init->expression&&init->arguments.empty()&&
            f->constructor&&!f->destructor&&!f->is_operator&&!f->is_explicit&&!f->is_virtual&&
            !f->overridden&&f->copy_kind==CopyKind::None&&f->defaulted&&f->defined&&f->synthesized&&
            f->is_inline&&f->inline_member&&IsVoid(f->type->element)&&(!c->default_constructor||c->default_constructor==f);
    }
    bool destructor(Record& r,const Decl* decl,const Record* base,bool dynamic) {
        if(!decl||decl->kind!=DeclKind::SpecialMember)return false;
        const auto& d=static_cast<const SpecialMemberDecl&>(*decl);
        const auto* f=s.function(d.declared);
        if(!signature(r.type,d.declared,f,d.declarator,0,false,true,base!=nullptr)||
           !special_name(d,r.type,false)||d.initializer||!f->destructor||f->constructor||f->is_operator||
           f->is_explicit||f->synthesized||f->defaulted||f->defined||f->is_inline||f->inline_member||
           f->is_virtual!=dynamic||f->overridden!=(base?base->destroy:nullptr)||f->copy_kind!=CopyKind::None||
           f!=r.type->destructor||!IsVoid(f->type->element)||(dynamic&&f->vtable_slot!=0)||
           d.specifiers.size!=unsigned(dynamic&&!base)||(!d.specifiers.empty()&&!token(d.specifiers[0],TokenKind::KW_VIRTUAL)))
            return false;
        r.destroy=f;
        return true;
    }
    bool text_type(const Type* t) {
        return s.checked_type(t)&&t->kind==TypeKind::Pointer&&!t->cv&&s.checked_type(t->element)&&
            t->element->cv==kConst&&t->element->kind==TypeKind::Fundamental&&
            t->element->fundamental==FundamentalType::Char&&t->target==target_model::Target::Linux;
    }
    bool observer(Record& r,const Decl* decl,const Record* base,bool dynamic) {
        if(!decl||decl->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        const unsigned prefix=dynamic&&!base;
        if(d.decomposition||d.attributes||d.declarators.size!=1||d.specifiers.size!=prefix+2||
           (prefix&&!token(d.specifiers[0],TokenKind::KW_VIRTUAL))||
           !token(d.specifiers[prefix],TokenKind::KW_CONST)||!token(d.specifiers[prefix+1],TokenKind::KW_CHAR))
            return false;
        const auto& item=d.declarators[0];
        const auto* f=s.function(item.declared);
        if(!signature(r.type,item.declared,f,item.declarator,0,true,true,base!=nullptr)||
           item.initializer||!s.cast_reference_declarator(item.declarator,TokenKind::OP_STAR,false,true)||
           !s.expected_param_name(item.declarator->name,f->name)||f->constructor||f->destructor||
           f->is_operator||f->is_explicit||f->defaulted||f->defined||f->is_inline||f->inline_member||
           f->synthesized||f->copy_kind!=CopyKind::None||!text_type(f->type->element)||
           f->is_virtual!=dynamic||f->overridden!=(base?base->observe:nullptr)||
           (base&&base->observe->name!=f->name)||(dynamic&&f->vtable_slot!=2))return false;
        r.observe=f;
        return true;
    }
    const Scope* named_scope(const ClassEntity* c,const Name* n) {
        if(!s.plain_name(n)||n->global||n->typename_keyword||n->components.size>5)return nullptr;
        if(!n->qualified())return c->owner;
        const auto* e=s.graph_.names.find(c->owner,c->name);
        if(!e||!e->tag||e->tag->entity!=c)return nullptr;
        const auto* ns=s.graph_.global;
        for(unsigned i=0;i+1<n->components.size;++i) {
            ns=s.invoke_namespace(ns,n->components[i],e->tag->ordinal);
            if(!ns)return nullptr;
        }
        return ns;
    }
    bool field(const ClassEntity* c,const Decl* d,bool opaque) {
        const auto* m=c->members;
        if(c->member_count!=1||!m||m!=c->last_member||m->next||m->ordinal||m->packed||m->overlapping||
           m->bit_field||m->access!=Access::Private||!m->variable||m->variable->kind!=EntityKind::Variable||d->kind!=DeclKind::Simple)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(decl.attributes||decl.decomposition||decl.specifiers.size!=1||decl.declarators.size!=1||
           decl.specifiers[0].kind!=DeclSpecKind::Name)return false;
        const auto& x=decl.declarators[0];
        const auto* b=x.declared;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        if(!b||b->kind!=BindingKind::Variable||b->access!=Access::Private||b->entity!=v||
           b->name!=v->name||b->declared_in!=c->scope||!s.binding_identity(b)||v->owner!=c->scope||
           b->hidden||b->invisible||b->introduced_by_using||v->data_member!=m||!v->member||
           v->is_static||v->is_mutable||v->alignment_request||v->member_initializer||x.initializer)return false;
        const auto* n=decl.specifiers[0].name;
        const auto* owner=named_scope(c,n);
        const auto* t=v->type;
        if(!owner||t->cv)return false;
        if(opaque) {
            if(!s.cast_reference_declarator(x.declarator,TokenKind::OP_STAR,false,false)||
               !s.expected_param_name(x.declarator->name,v->name)||t->kind!=TypeKind::Pointer)return false;
            t=t->element;
        }else if(!s.probe_name(x.declarator,b,c->scope,false))return false;
        const auto* target=s.checked_type(t)&&t->kind==TypeKind::Class&&!t->cv?ClassOf(t):nullptr;
        if(!target||target->owner!=owner||target->name!=n->last().identifier||!s.same_type(t,target->type))return false;
        if(opaque)return s.inert_opaque_classes_.contains(target);
        return seen_.contains(target)&&!target->dynamic;
    }
    static bool parameter(const ParameterDeclaration* p) {
        return p&&!p->default_argument&&!p->explicit_object&&!p->c_register_storage&&!p->requirement_type_dependent;
    }
    // Parameter declarations use an unnamed declarator even though
    // they are not abstract type-ids. Check the sole indirection itself.
    bool parameter_pointer(const Declarator* w,TokenKind op,bool optional_name) {
        if(!w||w->nested||w->attributes||w->pack!=PackPosition::None||w->c_prototype_star||
           w->c_nested_type_attributes||!w->suffixes.empty()||w->pointers.size!=1||
           (w->name&&(!optional_name||w->abstract||!s.plain_name(w->name)||w->name->qualified())))return false;
        const auto& part=w->pointers[0];
        return part.kind==op&&!part.alternative&&!part.class_name&&part.cv.empty()&&!part.atomic;
    }
    bool text_argument(const ParameterDeclaration* p,const Type* t) {
        return parameter(p)&&p->specifiers.size==2&&token(p->specifiers[0],TokenKind::KW_CONST)&&
            token(p->specifiers[1],TokenKind::KW_CHAR)&&text_type(t)&&p->declarator&&
            parameter_pointer(p->declarator,TokenKind::OP_STAR,true);
    }
    bool length_argument(const ClassEntity* c,const ParameterDeclaration* p,const Type* t) {
        if(!parameter(p)||p->specifiers.size!=1||p->specifiers[0].kind!=DeclSpecKind::Name||
           !s.checked_type(t)||t->kind!=TypeKind::Fundamental||t->cv||
           t->fundamental!=FundamentalType::UnsignedLongInt||FundamentalTypeSize(t->fundamental,t->target)!=8||
           !(s.selector_empty_declarator(p->declarator)||s.iterator_name(p->declarator,false)))return false;
        const auto* n=p->specifiers[0].name;
        const auto* ns=named_scope(c,n);
        const auto* e=ns?s.graph_.names.find(ns,n->last().identifier):nullptr;
        const auto* b=e&&!e->value?e->type:nullptr;
        return b&&b->kind==BindingKind::TypeAlias&&b->declared_in==ns&&!b->aligned_alias&&
            s.binding_identity(b)&&s.same_type(t,b->type);
    }
    bool const_reference(const ClassEntity* c,const ParameterDeclaration* p,const Type* t,bool self) {
        if(!parameter(p)||p->specifiers.size!=2||!token(p->specifiers[0],TokenKind::KW_CONST)||
           p->specifiers[1].kind!=DeclSpecKind::Name||!s.checked_type(t)||t->kind!=TypeKind::LValueReference||
           t->cv||!s.checked_type(t->element)||t->element->cv!=kConst||
           !parameter_pointer(p->declarator,TokenKind::OP_AMP,false))return false;
        const auto* n=p->specifiers[1].name;
        if(!s.plain_name(n)||n->qualified())return false;
        if(self)return s.expected_param_name(n,c->name)&&s.same_type(t->element->unqualified,c->type);
        const auto* e=s.graph_.names.find(c->owner,n->last().identifier);
        return e&&e->type&&s.forwards_.alias(e->type)&&s.same_type(e->type->type,t->element->unqualified);
    }
    enum Param { Text, Sized, Copy, String };
    bool construct(const ClassEntity* c,const Decl* piece,Param form,bool priv=false) {
        if(piece->kind!=DeclKind::SpecialMember)return false;
        const auto& d=static_cast<const SpecialMemberDecl&>(*piece);
        const auto* f=s.function(d.declared);
        const auto& specs=d.specifiers;
        const bool typed=form==String;
        const bool copy=form==Copy;
        const bool explicit_form=form==Text||typed;
        const bool later=typed&&f&&f->defined;
        if(!signature(c,d.declared,f,d.declarator,form==Sized?2:1,false,copy,false,priv,later)||
           !special_name(d,c,true)||d.initializer||!f->constructor||f->destructor||(f->defined&&!later)||
           f->is_operator||f->is_explicit!=explicit_form||f->defaulted||f->synthesized||f->is_virtual||
           f->overridden||f->is_inline!=typed||f->inline_member||!IsVoid(f->type->element)||
           f->copy_kind!=(copy?CopyKind::CopyConstructor:CopyKind::None)||
           specs.size!=unsigned(explicit_form)+unsigned(typed)||(typed&&!token(specs[0],TokenKind::KW_INLINE))||
           (explicit_form&&!token(specs[typed],TokenKind::KW_EXPLICIT)))return false;
        const auto& p=d.declarator->suffixes[0].parameters->parameters;const auto* t=f->type;
        if(typed||copy)return const_reference(c,p[0],t->params[0],copy);
        return text_argument(p[0],t->params[0])&&(form!=Sized||length_argument(c,p[1],t->params[1]));
    }
    bool assign(const ClassEntity* c,const Decl* piece) {
        if(piece->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*piece);
        if(d.attributes||d.decomposition||d.specifiers.size!=1||d.specifiers[0].kind!=DeclSpecKind::Name||
           !s.expected_param_name(d.specifiers[0].name,c->name)||d.declarators.size!=1)return false;
        const auto& var=d.declarators[0];const auto* w=var.declarator;
        const auto* f=s.function(var.declared);
        if(!signature(c,var.declared,f,w,1,false,true,false)||var.initializer||!f->is_operator||
           f->operator_token!=TokenKind::OP_ASS||f->copy_kind!=CopyKind::CopyAssignment||f->constructor||
           f->destructor||f->is_explicit||f->defaulted||f->defined||f->synthesized||f->is_virtual||
           f->overridden||f->is_inline||f->inline_member||w->pointers.size!=1||
           w->name->last().kind!=NameComponentKind::Operator||w->name->last().op!=TokenKind::OP_ASS)return false;
        const auto& op=w->pointers[0];
        const auto* result=f->type->element;
        return op.kind==TokenKind::OP_AMP&&!op.alternative&&!op.class_name&&!op.atomic&&op.cv.empty()&&
            result->kind==TypeKind::LValueReference&&!result->cv&&s.same_type(result->element,c->type)&&
            const_reference(c,f->parameters->parameters[0],f->type->params[0],true);
    }
    bool message_interface(Record& r,const ClassSpecifier& w,const Record* base) {
        const auto* c=r.type;const auto& m=w.members;
        if(!base) {
            return !c->dynamic&&!c->polymorphic&&!c->virtuals&&m.size==8&&field(c,m[0],true)&&access(m[1])&&
                construct(c,m[2],Text)&&construct(c,m[3],Sized)&&construct(c,m[4],Copy)&&
                assign(c,m[5])&&destructor(r,m[6],nullptr,false)&&observer(r,m[7],nullptr,false);
        }
        const bool owns=m.size==9;
        if(owns) {
            if(!base->create||!field(c,m[0],false)||!construct(c,m[1],Sized,true))return false;
        }else if(m.size!=6||!base->type->member_count||c->member_count||c->members||c->last_member)return false;
        unsigned i=owns?2:0;
        if(!access(m[i])||!construct(c,m[i+1],Text)||!construct(c,m[i+2],String)||
           !construct(c,m[i+3],Copy)||!assign(c,m[i+4])||!destructor(r,m[i+5],base,true))return false;
        r.message=s.function(static_cast<const SpecialMemberDecl*>(m[i+1])->declared);
        r.adapter=static_cast<const SpecialMemberDecl*>(m[i+2])->declared;
        if(!r.message||!r.adapter)return false;
        if(owns)r.sized=s.function(static_cast<const SpecialMemberDecl*>(m[1])->declared);
        else {
            r.observe=base->observe;
            messages_.push_back(r.message);
        }
        return (!owns||observer(r,m[i+6],base,true))&&virtual_members(r);
    }
    bool simple_interface(Record& r,const ClassSpecifier& w,const Record* base) {
        const auto& m=w.members;
        return m.size==4&&!r.type->members&&!r.type->last_member&&!r.type->member_count&&(!base||base->create)&&access(m[0])&&
            default_constructor(r,m[1],base)&&destructor(r,m[2],base,true)&&observer(r,m[3],base,true);
    }
    // A class with no data may derive from a directly checked exception
    // interface and override its observer with a single returned string
    // literal. No runtime use of the class, vtable or overrides is proved.
    bool deleting_operator(const FunctionEntity* f) {
        if(!f||!f->name||f->owner!=s.graph_.global||!f->is_operator||f->operator_array||
           f->operator_token!=TokenKind::KW_DELETE||f->allocation!=AllocationRole::Delete||
           f->member||f->defined||f->body||f->deleted||f->is_inline||f->used||f->internal_linkage||
           f->c_linkage||f->templated||f->instantiated||f->contracts||f->default_arguments||
           f->noexcept_pending||!f->nothrow||!s.explicit_abi_supported(f)||s.graph_.symbol_attributes(f)||
           s.graph_.asm_label(f)||!s.checked_type(f->type))return false;
        const auto* t=f->type->canonical;
        if(t->kind!=TypeKind::Function||t->function_cv||t->variadic||t->param_count!=1||
           !t->params||!IsVoid(t->element)||!s.new_pointer(t->params[0]))return false;
        const auto* group=s.graph_.names.find(s.graph_.global,f->name);
        unsigned matches=0;
        for(const auto* p=group?group->functions:nullptr;p;p=p->next) {
            if(!s.step(UINT32_MAX))return false;
            if(s.function(p->binding)==f)++matches;
        }
        if(matches!=1)return false;
        if(!invoked(f)&&!f->odr_use_observations)return true;
        // The ordinary ABI declaration can precede or follow this leaf.
        // Save the exact target of the single unexecuted forwarding call.
        // finish() requires its provider identity; audit_dormant_new()
        // independently accounts for the call body, demand and use count.
        if(f->definition_demanded||f->demands||f->last_demand||f->odr_use_observations!=1||
           !f->demand_node||!f->demand_node->call||f->demand_node->function!=f||
           (delete_provider_&&delete_provider_!=f))return false;
        delete_provider_=f;
        return true;
    }
    bool literal_leaf(Record& r,const ClassSpecifier& w,const Record* base) {
        const auto* c=r.type;
        const auto& m=w.members;
        const auto* v=c->virtuals;
        const auto* t=c->destructor;
        if(!base||!base->create||base->type->base_count||base->type->members||base->type->templ||
           !base->destroy||base->destroy->defined||!base->observe||base->observe->defined||
           !access(m[0])||c->members||c->last_member||c->member_count||!c->dynamic||!c->polymorphic||
           !v||v->vtable_size!=3||v->vtable||v->group||v->pure_count||v->secondary_bases||v->key_function||
           v->primary_base!=c->bases||v->virtual_bases||v->virtual_base_count||
           !deleting_operator(v->deleting_deallocator))return false;
        if(!t||t->owner!=c->scope||!t->implicit||!t->destructor||t->constructor||t->defaulted||!t->defined||
           t->deleted||t->body||t->scope||t->templ||t->instantiated||!t->is_virtual||t->is_override||
           t->overridden!=base->destroy||t->vtable_slot||!t->is_inline||!t->nothrow||
           t->odr_use_observations||invoked(t)||!function_type(t,0,false)||!IsVoid(t->type->element))return false;
        if(m.size==3) {
            if(!default_constructor(r,m[1],base)||r.create->odr_use_observations)return false;
        }else if(m.size!=2||c->default_constructor||c->implicit_default_constructor)return false;
        const auto* item=m[m.size-1];
        if(item->kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(*item);
        const auto* f=s.function(d.declared);
        if(!signature(c,d.declared,f,d.declarator,0,true,true,true,false,false,true)||
           !f->body||f->body!=&d.body||!d.body.body||d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||
           !f->scope||f->scope->parent!=c->scope||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||
           f->definition_location!=d.location+1||f->definition_ordinal!=d.declared->ordinal||
           d.attributes||d.specifiers.size!=2||!token(d.specifiers[0],TokenKind::KW_CONST)||
           !token(d.specifiers[1],TokenKind::KW_CHAR)||
           !s.cast_reference_declarator(d.declarator,TokenKind::OP_STAR,false,true)||
           !s.expected_param_name(d.declarator->name,f->name)||f->constructor||f->destructor||
           f->is_operator||f->is_explicit||f->defaulted||!f->defined||!f->is_inline||!f->inline_member||
           f->synthesized||f->copy_kind!=CopyKind::None||!text_type(f->type->element)||
           !f->is_virtual||f->overridden!=base->observe||base->observe->name!=f->name||f->vtable_slot!=2||
           s.graph_.symbol_attributes(f)||s.graph_.asm_label(f)||f->odr_use_observations||invoked(f))return false;
        const auto& statements=d.body.body->items;
        typename Source::Query query{};
        if(statements.size!=1||!s.query_literal(query,s.inert_return(statements[0]),Source::QueryAtom::Read))
            return false;
        r.destroy=t;r.observe=f;
        return true;
    }
    bool hierarchy(const ClassEntity* c,const ClassSpecifier& w,const Record*& base) {
        if(c->base_count!=w.bases.size||c->base_count>1||w.has_base_clause!=bool(c->base_count))return false;
        if(!c->base_count)return !c->bases&&!c->last_base;
        const auto& written=w.bases[0];
        const auto* edge=c->bases;
        if(!edge||edge!=c->last_base||edge->next||edge->dependent||edge->is_virtual||
           edge->access!=Access::Public||!edge->base||edge->base->kind!=EntityKind::Class||
           written.is_virtual||written.dependent||!written.has_access||written.access!=TokenKind::KW_PUBLIC||
           written.pack||!s.expected_param_name(written.name,edge->base->name)||edge->base->owner!=c->owner)
            return false;
        const auto* parent=static_cast<const ClassEntity*>(edge->base);
        const auto pos=seen_.find(parent);
        if(pos==seen_.end()||!parent->dynamic||!pos->second.destroy||!pos->second.observe||
           pos->second.observe->defined)return false;
        base=&pos->second;
        return true;
    }
#include "sema/native_strict_message_layout.inc"
    // With an alignment enum in scope, usual_deallocation queries
    // type_size for the implicit virtual destructor. Observe the cached
    // primary vptr layout on both endpoints; never initiate layout here.
    // The owning parent can also be cached by a checked ABI query.
    // A completed root without a matching use still fails.
    bool deletion_layout(const ClassEntity* c,const Record* base,unsigned members) {
        const bool leaf=base&&members==3&&base->sized;
        if(c->layout==FactState::NotStarted)return !leaf||!s.observed_new_alignment();
        if(members==8||members==9)return message_layout(c,base,members);
        if(!cached_layout(c,leaf?16:8)||c->members||c->last_member||c->member_count)return false;
        if(!base) {
            if(members!=4||deletion_root_)return false;
            deletion_root_=c;
            return true;
        }
        if(members>=4||!c->bases||c->bases->offset||!delete_provider_||
           c->virtuals->deleting_deallocator!=delete_provider_||
           !s.inert_new_providers_.contains(delete_provider_)||!s.observed_new_alignment())return false;
        if(leaf) {
            // adapter_leaf proved both constructors and the implicit
            // destructor. Its checked primary parent must be cached too.
            if(layouts_.leaf||!layouts_.count||layouts_.parents[0]!=base->type||
               adapters_.functions[A::DomainDtor]!=c->destructor)return false;
            layouts_.leaf=c;
        }else if(deletion_root_!=base->type)return false;
        deletion_observed_=true;
        return true;
    }
    bool virtual_members(const Record& r) {
        const auto* v=r.type->virtuals;
        // Two destructor slots followed by the const observer in the raw
        // semantic graph. Never request layout or construct a lazy vtable.
        return r.type->dynamic&&r.type->polymorphic&&v&&v->vtable_size==3&&!v->pure_count&&
            v->key_function==r.destroy&&v->primary_base==r.type->bases&&!v->secondary_bases&&
            !v->virtual_base_count&&!v->virtual_bases&&!v->deleting_deallocator&&!v->vtable&&!v->group;
    }
#include "sema/native_strict_exception_adapter.inc"
public:
    explicit Declarations(Source& source):s(source) {}
    bool active() const {return !seen_.empty();}
    bool contains(const ClassEntity* c) const {return seen_.contains(c);}
    bool default_target(const ClassEntity* c,const FunctionEntity* f) const {
        const auto it=seen_.find(c);
        return f&&it!=seen_.end()&&it->second.create==f&&materialized_.contains(f);
    }
    bool parse_targets(const FunctionEntity* invalid,const FunctionEntity* range,const Scope* owner) const {
        if(!invalid||!range||invalid==range||messages_.size()!=4||messages_[1]!=invalid||messages_[2]!=range||
           !materialized_.contains(invalid)||!materialized_.contains(range))return false;
        const Entity* shared=nullptr;
        for(unsigned i=0;i<4;++i) {
            const auto* m=messages_[i];
            const auto* c=static_cast<const ClassEntity*>(m->owner->entity);
            const auto p=seen_.find(c);
            if(p==seen_.end()||p->second.message!=m||c->owner!=owner||!c->bases||c->bases->next||
               !c->bases->base||(i&&((c->bases->base==shared)!=(i<3))))return false;
            if(!i)shared=c->bases->base;
        }
        return true;
    }
    void finish(const FunctionEntity* accounted,const FunctionEntity* invalid,const FunctionEntity* range) {
        // Also reject materializations recorded in bodies not reached by
        // the current runtime root walk. A deferred demand is not a proof.
        if(delete_provider_&&!s.inert_new_providers_.contains(delete_provider_))
            s.unknown(UINT32_MAX,"unmatched exception deallocation provider");
        if(!adapter_finish())s.unknown(later_?later_->definition_location-1:UINT32_MAX,
                                       "out-of-line constructor lacks an independent body proof");
        if(!complete_message_layouts())s.unknown(UINT32_MAX,"unmatched message interface layout");
        if(deletion_root_&&!deletion_observed_&&!layouts_.count)
            s.unknown(UINT32_MAX,"unmatched virtual deallocation layout");
        for(const auto& entry:materialized_) {
            if(adapters_.closed&&adapter_member(entry.first))continue;
            if(entry.first!=accounted&&entry.first!=invalid&&entry.first!=range)
                s.unknown(entry.second,"member demand on declaration-only interface requires a runtime proof");
        }
    }
    bool declaration(const ClassDecl& d,const Scope* owner) {
        if(s.summaries_||s.unexpected_enrolled_||s.expected_provider_witness_||s.allocation_role_||
           s.analyzer_.c_source()||!owner||owner->kind!=ScopeKind::Namespace||
           d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        if(!w||w->key!=TokenKind::KW_CLASS||w->final||w->pack||w->attributes||w->storage||
           w->members.size<2||w->members.size>9||!Source::plain_name(w->name)||w->name->qualified()||w->name->typename_keyword)return false;
        const auto* entry=s.graph_.names.find(owner,w->name->last().identifier);
        const auto* tag=entry&&entry->type==entry->tag&&!entry->value?entry->tag:nullptr;
        if(!tag||!tag->entity||tag->entity->kind!=EntityKind::Class||tag->kind!=BindingKind::Type||
           tag->declared_in!=owner||tag->introduced_by_using||tag->invisible||!s.binding_identity(tag)||
           !s.isolated_at(owner,tag->ordinal))return false;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        if(c->templ||!c->complete||c->anonymous||c->owner!=owner||c->name!=tag->name||c->key!=w->key||
           !c->scope||c->scope->parent!=owner||c->scope->kind!=ScopeKind::Class||c->scope->directives||
           c->scope->entity!=c||c->not_aggregate!=(w->members.size!=2)||c->user_declared_constructor!=(w->members.size!=2)||c->empty||
           c->members_initialized||c->dependent_bases||c->inherits_constructors||
           c->has_conversion_functions||c->pack||c->packed||c->may_alias||c->alignment_request||
           !s.checked_type(c->type)||c->type->cv||
           c->type->target!=target_model::Target::Linux||ClassOf(c->type)!=c)return false;
        for(auto* m:w->members)if(!m||!s.step(m->location))return false;
        Record r{c};
        const Record* base=nullptr;
        if(!hierarchy(c,*w,base))return false;
        if(w->members.size<4) {
            if(w->members.size==3&&w->members[2]->kind==DeclKind::SpecialMember) {
                if(!adapter_leaf(r,*w,base))return false;
            }else if(!literal_leaf(r,*w,base))return false;
        }else if(w->members.size==4) {
            if(!simple_interface(r,*w,base)||!virtual_members(r))return false;
        }else if(!message_interface(r,*w,base))return false;
        if(!deletion_layout(c,base,w->members.size))return false;
        for(const auto* f:{c->copy_constructor,c->move_constructor,c->copy_assignment,c->move_assignment})
            note_demand(f,d.location);
        if(!seen_.emplace(c,r).second)return false;
        ++s.out_.lookup_identity_checks;
        return true;
    }
};
}

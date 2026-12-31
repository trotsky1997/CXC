// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "sema/analyzer.h"
#include "sema/entity_records.h"
#include "sema/semantic_graph.h"
#include "sema/vtable_records.h"
#include "syntax/ast.h"
#include <unordered_map>

namespace sema::strict_interface {
using namespace syntax;
// Body-free interfaces are not constructible records in the Strict value
// domain. Check their actual member bindings, override chain and language
// types. No layout, virtual dispatch, constructor or handler is authorized.
template<class Source>
class Declarations {
    Source& s;
    struct Record {
        const ClassEntity* type=nullptr;
        const FunctionEntity* create=nullptr;
        const FunctionEntity* destroy=nullptr;
        const FunctionEntity* observe=nullptr;
    };
    std::unordered_map<const ClassEntity*,Record> seen_;
    bool materialized_=false;
    uint32_t demand_=UINT32_MAX;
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
                   unsigned n,bool cv,bool nt,bool over,bool priv=false) {
        if(!b||!f||b->kind!=BindingKind::Function||b->access!=(priv?Access::Private:Access::Public)||
           b->introduced_by_using||b->hidden||b->invisible||b->declared_in!=c->scope||!s.binding_identity(b)||
           f->owner!=c->scope||!f->has_implicit_object()||!f->name||f->name!=b->name||
           f->templated||f->explicit_object||f->is_static||f->deleted||f->pure||f->is_final||
           f->implicit||f->instantiated||f->is_consteval||f->is_constexpr||f->templ||f->template_parameters||
           f->constraint_predicate||f->contracts||f->conversion||f->inherited||((f->inits||f->init_count)&&!f->defaulted)||
           f->primary||f->scope||f->delegation||f->delegate||f->default_arguments||f->definition_location||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->body||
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
        if(suffix.kind!=DeclaratorSuffixKind::Function||!params||params!=f->parameters||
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
            if(node->binding!=b||found)return false;
            found=true;
        }
        if(invoked(f)&&!materialized_){materialized_=true;demand_=w->name->location;}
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
    bool simple_interface(Record& r,const ClassSpecifier& w,const Record* base) {
        const auto& m=w.members;
        return m.size==4&&!r.type->member_count&&access(m[0])&&
            default_constructor(r,m[1],base)&&destructor(r,m[2],base,true)&&observer(r,m[3],base,true);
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
        if(pos==seen_.end()||!parent->dynamic||!pos->second.destroy||!pos->second.observe)return false;
        base=&pos->second;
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
public:
    explicit Declarations(Source& source):s(source) {}
    bool active() const {return !seen_.empty();}
    bool contains(const ClassEntity* c) const {return seen_.contains(c);}
    void finish() {
        // Also reject materializations recorded in bodies not reached by
        // the current runtime root walk. A deferred demand is not a proof.
        if(materialized_)s.unknown(demand_,"member demand on declaration-only interface requires a runtime proof");
    }
    bool declaration(const ClassDecl& d,const Scope* owner) {
        if(s.summaries_||s.unexpected_enrolled_||s.expected_provider_witness_||s.allocation_role_||
           s.analyzer_.c_source()||!owner||owner->kind!=ScopeKind::Namespace||
           d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        if(!w||w->key!=TokenKind::KW_CLASS||w->final||w->pack||w->attributes||w->storage||
           w->members.size!=4||!Source::plain_name(w->name)||w->name->qualified()||w->name->typename_keyword)return false;
        const auto* entry=s.graph_.names.find(owner,w->name->last().identifier);
        const auto* tag=entry&&entry->type==entry->tag&&!entry->value?entry->tag:nullptr;
        if(!tag||!tag->entity||tag->entity->kind!=EntityKind::Class||tag->kind!=BindingKind::Type||
           tag->declared_in!=owner||tag->introduced_by_using||tag->invisible||!s.binding_identity(tag)||
           !s.isolated_at(owner,tag->ordinal))return false;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        if(c->templ||!c->complete||c->anonymous||c->owner!=owner||c->name!=tag->name||c->key!=w->key||
           !c->scope||c->scope->parent!=owner||c->scope->kind!=ScopeKind::Class||c->scope->directives||
           c->scope->entity!=c||!c->not_aggregate||!c->user_declared_constructor||c->empty||
           c->members_initialized||c->members||c->last_member||c->dependent_bases||c->inherits_constructors||
           c->has_conversion_functions||c->pack||c->packed||c->may_alias||c->alignment_request||
           c->layout!=FactState::NotStarted||!s.checked_type(c->type)||c->type->cv||
           c->type->target!=target_model::Target::Linux||ClassOf(c->type)!=c)return false;
        for(auto* m:w->members)if(!m||!s.step(m->location))return false;
        Record r{c};
        const Record* base=nullptr;
        if(!hierarchy(c,*w,base)||!simple_interface(r,*w,base)||!virtual_members(r))return false;
        for(const auto* f:{c->copy_constructor,c->move_constructor,c->copy_assignment,c->move_assignment})
            if(invoked(f)&&!materialized_){materialized_=true;demand_=d.location;}
        if(!seen_.emplace(c,r).second)return false;
        ++s.out_.lookup_identity_checks;
        return true;
    }
};
}

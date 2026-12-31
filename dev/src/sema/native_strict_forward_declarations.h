// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sema/analyzer.h"
#include "sema/entity_records.h"
#include "sema/semantic_graph.h"
#include "sema/template_records.h"
#include "syntax/ast.h"
#include <unordered_map>
#include <unordered_set>

namespace sema::strict_interface {
using namespace syntax;
// Body-free primary heads and complete spelling of aliases for opaque
// character containers. Even an unevaluated extra template-id matters:
// the check reconciles the exact specialization cache, not just calls.
template<class Source,class Audit>
class Forwards {
    Source& s;
    std::unordered_set<const ClassEntity*> declarations_,expected_;
    std::unordered_map<const Entity*,const Binding*> aliases_;
    const Decl* deferred_=nullptr;
    bool argument(const TemplateArgument& a,const Type* t) {
        if(a.pack||a.expression||!a.type||a.type->specifiers.size!=1||
           !s.selector_empty_declarator(a.type->declarator)||!s.checked_type(t)||t->cv||
           t->kind!=TypeKind::Fundamental||t->fundamental!=FundamentalType::Char||
           t->target!=target_model::Target::Linux)return false;
        const auto& spec=a.type->specifiers[0];
        return spec.kind==DeclSpecKind::Keyword&&spec.keyword==TokenKind::KW_CHAR&&!spec.operand;
    }
    const ClassEntity* formation(const Name* n,const Type* t,const Scope* owner,const Decl& site,unsigned count) {
        const auto* c=s.checked_type(t)&&t->kind==TypeKind::Class&&!t->cv?ClassOf(t):nullptr;
        const auto* f=c?c->templ:nullptr;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !s.invoke_component(n->last(),count)||!f||f->role!=TemplateRole::Specialization||
           !declarations_.contains(f->pattern)||!s.invoke_tag(f->pattern,owner,n->last())||
           f->dependent||f->argument_count!=count||!f->arguments||!s.same_type(c->type,t)||
           f->pattern->templ->head->count!=count||f->specialization_location!=n->last().location||
           f->alias_stand_in||f->partial||f->explicit_instantiation||f->extern_instantiation||
           f->primary_arguments||!argument(n->last().arguments[0],f->arguments[0]))return nullptr;
        if(c->complete||c->scope||c->layout!=FactState::NotStarted||f->definition||
           f->definition_parameters||f->definition_state!=FactState::NotStarted||f->explicit_specialization)
            deferred_=&site;
        return c;
    }
public:
    explicit Forwards(Source& source):s(source){}
    bool active() const {return !declarations_.empty();}
    bool contains(const ClassEntity* c) const {
        return declarations_.contains(c)||(c&&c->templ&&declarations_.contains(c->templ->pattern));
    }
    bool alias(const Binding* b) const {
        if(!b||!b->entity)return false;
        const auto item=aliases_.find(b->entity);
        if(item==aliases_.end())return false;
        const auto* first=item->second;
        return b->kind==BindingKind::TypeAlias&&b->ordinal==first->ordinal&&b->name==first->name&&
            b->declared_in==first->declared_in&&!b->aligned_alias&&!b->introduced_by_using&&
            !b->hidden&&!b->invisible&&s.same_type(b->type,first->type);
    }
    bool declaration(const TemplateDecl& t,const Scope* owner) {
        if(!t.parameters||t.parameters->parameters.empty()||t.parameters->parameters.size>4||
           t.kind!=DeclKind::Template||TemplateConstraint(t)||!t.declaration||
           t.declaration->kind!=DeclKind::Class||!owner||owner->kind!=ScopeKind::Namespace||
           s.summaries_||s.allocation_role_||s.unexpected_enrolled_||s.expected_provider_witness_||
           s.analyzer_.c_source())return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        if(spec.kind!=DeclSpecKind::Elaborated||(spec.keyword!=TokenKind::KW_CLASS&&spec.keyword!=TokenKind::KW_STRUCT)||
           !s.plain_name(spec.name)||spec.name->qualified()||spec.name->typename_keyword)return false;
        const auto* entry=s.graph_.names.find(owner,spec.name->last().identifier);
        const auto* tag=entry&&entry->type==entry->tag&&!entry->value?entry->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||tag->hidden||tag->invisible||tag->introduced_by_using||
           !tag->entity||tag->entity->kind!=EntityKind::Class||tag->declared_in!=owner||!s.isolated_at(owner,tag->ordinal))
            return false;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        const auto* f=c->templ;const auto* h=f?f->head:nullptr;
        if(!h||!h->ordinal||tag->ordinal<=h->ordinal||h->count!=t.parameters->parameters.size||
           !h->parameters||!h->parameters[0]||h->target!=TemplateTarget::Type||h->trailing_pack!=h->count||
           !Audit::unconstrained(s.analyzer_,h)||f->role!=TemplateRole::Template||f->pattern||
           f->partial||f->alias_stand_in||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->argument_count||f->arguments||
           c->owner!=owner||c->name!=tag->name||c->key!=spec.keyword||!s.same_type(c->type,tag->type)||
           c->type->target!=target_model::Target::Linux||ClassOf(c->type)!=c||c->type->cv)return false;
        const auto* scope=h->parameters[0]->owner;
        if(!scope||scope->parent!=owner||scope->kind!=ScopeKind::TemplateParameters||scope->directives)return false;
        for(unsigned i=0;i<h->count;++i) {
            const auto* p=h->parameters[i];
            if(!s.step(t.location)||!p||p->owner!=scope||!s.selector_type_head(t.parameters->parameters[i],p,
                scope,i,false,nullptr,h->default_values?h->default_values[i]:nullptr))return false;
            if(h->defaults&&h->defaults[i]) {
                // A later redeclaration can add defaults. Do not treat it
                // as part of the initial declaration, or authorize its use.
                if(Audit::default_point(s.analyzer_,h,i)<=tag->ordinal)return false;
                deferred_=&t;
            }
        }
        if(f->partials||f->partial_positions) {
            if(c->key!=TokenKind::KW_CLASS)return false;
            deferred_=&t;
        }
        if(f->definition||f->definition_parameters||c->complete||c->scope||c->layout!=FactState::NotStarted) {
            if(!f->definition||f->definition_ordinal<=tag->ordinal)return false;
            deferred_=&t;
        }
        if(!declarations_.insert(c).second)return false;
        ++s.out_.lookup_identity_checks;
        return true;
    }
    // The original numeric proof retains exclusive ownership as soon
    // as an actual explicit numeric definition appears. No forward
    // witness may stand in for any required specialization.
    bool transfer_numeric(const ClassEntity* primary) {
        if(!declarations_.contains(primary)||primary->key!=TokenKind::KW_CLASS||
           !primary->templ||!primary->templ->head||primary->templ->head->count!=1)return false;
        return declarations_.erase(primary)==1;
    }
    bool policy_alias(const AliasDecl& d,const Scope* owner) {
        if(!active()||d.attributes||!d.name||!owner||owner->kind!=ScopeKind::Namespace)return false;
        const auto* b=d.declared;
        if(!b||b->kind!=BindingKind::TypeAlias||b->name!=d.name||b->declared_in!=owner||b->introduced_by_using||
           b->aligned_alias||b->dependent||!b->entity||b->entity->kind!=EntityKind::Typedef||
           b->entity->owner!=owner||!s.binding_identity(b)||!s.isolated_at(owner,b->ordinal))return false;
        const auto* name=s.invocation_name(d.type);
        if(!name||name->components.empty())return false;
        const unsigned count=name->last().arguments.size;
        if(count<2||count>4)return false;
        const auto* outer=formation(name,b->type,owner,d,count);
        if(!outer)return false;
        const ClassEntity* parts[4]={outer};
        for(unsigned i=1;i<count;++i) {
            const auto& arg=name->last().arguments[i];
            if(arg.expression||arg.pack||!arg.type)return false;
            const auto* policy=formation(s.invocation_name(arg.type),outer->templ->arguments[i],owner,d,1);
            if(!policy||!s.same_type(policy->templ->arguments[0],outer->templ->arguments[0]))return false;
            for(unsigned j=0;j<i;++j)if(parts[j]==policy)return false;
            parts[i]=policy;
        }
        for(unsigned i=0;i<count;++i)if(!expected_.insert(parts[i]).second)return false;
        if(!aliases_.emplace(b->entity,b).second)return false;
        ++s.out_.lookup_identity_checks;
        return true;
    }
    bool instance(const SpecializationKey& key,const Entity* e) {
        if(!active()||!key.primary||key.primary->kind!=EntityKind::Class||
           !declarations_.contains(static_cast<const ClassEntity*>(key.primary)))return true;
        if(!e||e->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(e);
        const auto* f=c->templ;
        return f&&f->pattern==key.primary&&f->arguments==key.arguments&&f->argument_count==key.count&&
            !f->dependent_repeats&&expected_.erase(c)==1;
    }
    void finish() {
        if(deferred_)s.unknown(deferred_->location,"completion or later default on a declaration-only class template");
        if(!expected_.empty())s.unknown(UINT32_MAX,"incomplete opaque policy alias formation audit");
    }
};
}

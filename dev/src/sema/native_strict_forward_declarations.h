// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sema/analyzer.h"
#include "sema/entity_records.h"
#include "sema/semantic_graph.h"
#include "sema/template_records.h"
#include "syntax/ast.h"
#include <unordered_map>
#include <unordered_set>
#include <vector>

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
    // A previously opaque unary policy may acquire a checked definition.
    // Keep it separate from all other unsupported completions.
    std::unordered_map<const ClassEntity*,const Decl*> completions_;
    // A diagnostic owner can name the narrow character policy before
    // or after its explicit specialization. Both roles must close on the
    // same class. An unrelated second forward is never discharged.
    const ClassEntity *repeated_=nullptr,*narrow_=nullptr;
    const Decl *repeat_site_=nullptr,*narrow_site_=nullptr;
    struct ViewRequest { const ClassEntity* primary; const Decl* site; };
    std::vector<ViewRequest> pending_views_;
    unsigned first_policy_request_=0;
    bool policy_repeat(const TemplateDecl& t,const ClassEntity* cls,const TemplateHead* h) {
        if(repeated_||!s.step(t.location)||cls->key!=TokenKind::KW_STRUCT||h->count!=1||cls->complete||cls->scope||
           cls->templ->definition||cls->templ->partials||cls->templ->partial_positions||
           (h->defaults&&h->defaults[0])||(h->default_values&&h->default_values[0]))return false;
        // Merged heads retain the first declaration's parameter identity.
        // A bare, type-only redeclaration has no use of its local name.
        // Require equivalence at the same canonical positional parameter.
        const auto* w=t.parameters->parameters[0];
        const auto* p=h->parameters[0];
        if(!w||!w->name||w->kind!=TemplateParameterKind::Type||w->pack||w->default_type||w->default_value||
           w->parameters||w->declarator||!w->specifiers.empty()||p->template_template||p->non_type||
           p->pack||p->index||p->depth||!p->canonical||!s.same_type(p->type,p->canonical->type))return false;
        repeated_=cls;
        repeat_site_=&t;
        ++s.out_.lookup_identity_checks;
        return true;
    }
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
           f->pattern->templ->head->count!=count||s.streams_.heads.contains(f->pattern)||
           f->alias_stand_in||f->partial||f->explicit_instantiation||f->extern_instantiation||
           f->primary_arguments||!argument(n->last().arguments[0],f->arguments[0]))return nullptr;
        if(count==1&&c->complete&&f->explicit_specialization&&c->key==TokenKind::KW_STRUCT) {
            if(narrow_||!f->pattern||f->pattern->owner!=owner)return nullptr;
            const bool defined=s.units_.narrow==c;
            if(!defined&&!s.stream_substituted_first(c)&&f->specialization_location!=n->last().location)return nullptr;
            first_policy_request_=defined?0u:n->last().location;
            narrow_=c;
            narrow_site_=&site;
            return c;
        }
        if(f->specialization_location!=n->last().location&&!(count==1&&s.stream_substituted_first(c)))return nullptr;
        if(c->complete||c->scope||c->layout!=FactState::NotStarted||f->definition||
           f->definition_parameters||f->definition_state!=FactState::NotStarted||f->explicit_specialization)
            deferred_=&site;
        return c;
    }
public:
    explicit Forwards(Source& source):s(source){}
    bool explicit_policy(const ClassEntity* c) const {
        return c&&(c==narrow_||expected_.contains(c));
    }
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
        if(declarations_.contains(c))return policy_repeat(t,c,h);
        if(h->count>=2&&h->defaults&&h->defaults[1]&&!f->partial_positions&&
           t.parameters->parameters[1]&&t.parameters->parameters[1]->default_type) {
            if(!s.stream_forward_declaration(t,c)||!declarations_.insert(c).second)return false;
            ++s.out_.lookup_identity_checks;
            return true;
        }
        const bool candidate=c->key==TokenKind::KW_CLASS&&h->count==2&&f->partial_positions==2&&
            !f->partials&&!f->definition&&!c->complete&&!c->scope&&h->defaults&&!h->defaults[0]&&h->defaults[1];
        for(unsigned i=0;i<h->count;++i) {
            const auto* p=h->parameters[i];
            if(!s.step(t.location)||!p||p->owner!=scope||!s.selector_type_head(t.parameters->parameters[i],p,
                scope,i,false,nullptr,h->default_values?h->default_values[i]:nullptr))return false;
            if(h->defaults&&h->defaults[i]) {
                // A later redeclaration can add defaults. Do not treat it
                // as part of the initial declaration, or authorize its use.
                const auto added=Audit::default_point(s.analyzer_,h,i);
                if(!candidate) {
                    if(added<=tag->ordinal)return false;
                    deferred_=&t;
                }else if(added?added<=tag->ordinal||s.views_.primary:s.views_.primary!=c)return false;
            }
        }
        if(candidate) {
            pending_views_.push_back({c,&t});
        }else if(f->partials||f->partial_positions) {
            if(c->key!=TokenKind::KW_CLASS)return false;
            deferred_=&t;
        }
        if(f->definition||f->definition_parameters||c->complete||c->scope||c->layout!=FactState::NotStarted) {
            if(!f->definition)return false;
            if(c->key==TokenKind::KW_CLASS&&h->count==1&&c->complete&&c->scope&&
               !f->partials&&!f->partial_positions&&f->definition_parameters&&
               (!h->defaults||!h->defaults[0])&&(!h->default_values||!h->default_values[0])) {
                if((f->definition_ordinal<=tag->ordinal&&s.alloc_.type!=c)||
                   !completions_.emplace(c,&t).second)return false;
            }else {
                if(f->definition_ordinal<=tag->ordinal)return false;
                deferred_=&t;
            }
        }
        if(!declarations_.insert(c).second)return false;
        ++s.out_.lookup_identity_checks;
        return true;
    }
    bool completion_parameter(const ClassEntity* c,const TemplateParameterEntity* p) {
        if(!c||!p||!completions_.contains(c)||!declarations_.contains(c)||!c->templ||
           c->templ->head->parameters[0]!=p||!p->canonical||p->index||p->depth)return false;
        const auto* scope=c->templ->definition_parameters;
        const auto* entry=scope&&p->name?s.graph_.names.find(scope,p->name):nullptr;
        const auto* b=entry?entry->type:nullptr;
        if(!b||!b->entity||entry->value||entry->tag||b->entity->kind!=EntityKind::TemplateParameter||
           scope==p->owner||scope->parent!=c->owner||scope->directives||b->declared_in!=scope||
           b->name!=p->name||b->introduced_by_using||b->hidden||b->invisible)return false;
        const auto* actual=static_cast<const TemplateParameterEntity*>(b->entity);
        return actual->owner==scope&&actual->name==p->name&&!actual->index&&!actual->depth&&
            !actual->pack&&!actual->template_template&&!actual->non_type&&actual->canonical==p->canonical&&
            s.same_type(actual->type,p->type);
    }
    bool pending_position(const ClassEntity* c) const {
        return declarations_.contains(c)&&completions_.contains(c);
    }
    bool transfer_position(const ClassEntity* c) {
        if(!c)return true;
        const auto it=completions_.find(c);
        if(it==completions_.end()||!s.step(it->second->location)||declarations_.erase(c)!=1)return false;
        completions_.erase(it);
        return true;
    }
    bool transfer_projection(const ClassEntity* primary) {
        const auto* f=primary?primary->templ:nullptr;
        if(!f||!f->head||f->head->count!=1||primary->key!=TokenKind::KW_STRUCT||
           primary->complete||primary->scope||f->definition||f->partials||f->partial_positions||
           (f->head->defaults&&f->head->defaults[0])||repeated_==primary)return false;
        for(const auto* c:expected_)
            if(!s.step(UINT32_MAX)||!c||!c->templ||c->templ->pattern==primary)return false;
        return declarations_.erase(primary)==1;
    }
    bool transfer_callable(const ClassEntity* primary) {
        // A verified completion accounts for every use of the forward
        // declaration. No pending opaque alias can change hands silently.
        const auto it=completions_.find(primary);
        if(it==completions_.end())return !declarations_.contains(primary);
        for(const auto* c:expected_)
            if(!s.step(it->second->location)||!c||!c->templ||c->templ->pattern==primary)return false;
        if(declarations_.erase(primary)!=1)return false;
        completions_.erase(it);
        return true;
    }
    bool transfer_allocator() {
        const auto* primary=s.alloc_.type;
        const auto it=completions_.find(primary);
        if(it==completions_.end())return true;
        const auto location=it->second->location;
        if(!s.step(location)||declarations_.erase(primary)!=1)return false;
        // The alias may already have requested the character specialization.
        // Charge that exact request once to the allocator cache audit.
        const ClassEntity* request=nullptr;
        for(const auto* c:expected_) {
            if(!s.step(location)||!c||!c->templ)return false;
            if(c->templ->pattern!=primary)continue;
            if(request||c->complete||!s.alloc_concrete(c)||++s.alloc_.requests>UINT8_MAX)return false;
            request=c;
        }
        if(request)expected_.erase(request);
        completions_.erase(it);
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
    // A second declaration of the same alias can name the owning
    // specialization after it is complete. Its outer and allocator
    // requests belong to the owner, not the declaration-only ledger.
    bool owner_alias(const AliasDecl& d,const Scope* scope,const Type* argument,const ClassEntity* policy) {
        const auto* id=s.invocation_name(d.type);
        if(!id||!d.declared||!d.declared->entity||!policy||!s.invoke_component(id->last(),3))return false;
        const auto& a=id->last().arguments[1];
        const auto* n=a.type?s.invocation_name(a.type):nullptr;
        return !a.pack&&!a.expression&&n&&formation(n,argument,scope,d,1)==policy&&
            narrow_==policy&&aliases_.emplace(d.declared->entity,d.declared).second;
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
        if(count==1)return s.stream_forward_alias(d,owner,name);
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
        for(unsigned i=0;i<count;++i)
            if(parts[i]!=narrow_&&!expected_.insert(parts[i]).second)return false;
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
        if(!f||f->pattern!=key.primary)return false;
        if(s.streams_.heads.contains(f->pattern))return s.stream_forward_key(key,c);
        if(f->arguments!=key.arguments||f->argument_count!=key.count||f->dependent_repeats==UINT8_MAX)return false;
        return 1u+f->dependent_repeats==s.stream_extra(c)+expected_.erase(c);
    }
    bool narrow_alias(const ClassEntity* c) const {return narrow_&&narrow_==c;}
    unsigned policy_point(const ClassEntity* c,unsigned written) const {
        if(s.stream_substituted_first(c))return 0;
        return narrow_alias(c)&&first_policy_request_?first_policy_request_:written;
    }
    bool earlier_view(const ClassEntity* c) const {return c&&declarations_.contains(c);}
    void finish() {
        const auto& streams=s.streams_.policy[0];
        const bool paired=streams.primary&&streams.primary==s.units_.policy&&
            streams.concrete[0]&&streams.concrete[0]==s.units_.narrow;
        if(repeated_&&(!paired||repeated_!=streams.primary)&&
           (!narrow_||repeated_!=s.units_.policy||narrow_->templ->pattern!=repeated_))
            s.unknown(repeat_site_->location,"duplicate unpaired opaque policy declaration");
        if(narrow_&&(!repeated_||narrow_!=s.units_.narrow||narrow_->templ->pattern!=s.units_.policy))
            s.unknown(narrow_site_->location,"unproved specialization of an opaque policy argument");
        for(const auto& request:pending_views_) {
            if(!s.step(request.site->location))return;
            if(request.primary!=s.views_.primary||request.primary!=s.loan_.text||!s.loan_.complete)
                s.unknown(request.site->location,"opaque view not bound to checked borrowing and character families");
        }
        if(!completions_.empty())
            s.unknown(completions_.begin()->second->location,"completion or later default on a declaration-only class template");
        if(deferred_)s.unknown(deferred_->location,"completion or later default on a declaration-only class template");
        if(!expected_.empty())s.unknown(UINT32_MAX,"incomplete opaque policy alias formation audit");
    }
};
}

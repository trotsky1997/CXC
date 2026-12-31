// SPDX-License-Identifier: Apache-2.0
// Range algorithms always complement the proved endpoint set. A class
// representation, a constraint result or an executable specialization
// outside this declaration ledger requires a separate runtime proof.
    struct AlgorithmDispatch {
        enum Phase { Empty, Output, Alias, Readable, Choice, Identity, Callable, Field, ThroughPointer,
                     Find, Match, Count, Modes, Test, Sort, Reverse, Transform, Objects };
        unsigned next=Empty;
        const ClassEntity *empty=nullptr,*output=nullptr,*identity=nullptr,*test=nullptr;
        const AliasTemplateEntity* alias=nullptr;
        const ConceptEntity* readable=nullptr;
        const ClassEntity* objects[9]={};
        const VariableEntity* values[9]={};
        const FunctionEntity* calls[9]={};
        const FunctionEntity* quantifier=nullptr;
        const EnumEntity* modes=nullptr;
        const ClassEntity* strip=nullptr;
        const Type* value=nullptr;
        unsigned actual=0;
        const FunctionEntity *choose=nullptr,*project[3]={};
    } alg_;
#include "sema/native_strict_algorithm_records.inc"
#include "sema/native_strict_algorithm_read.inc"
#include "sema/native_strict_algorithm_projection.inc"
#include "sema/native_strict_algorithm_operators.inc"
#include "sema/native_strict_algorithm_closure.inc"
#include "sema/native_strict_algorithm_targets.inc"
#include "sema/native_strict_algorithm_quantifiers.inc"
#include "sema/native_strict_algorithm_products.inc"
    bool algorithm_object(const ClassDecl& d,const Scope* owner) {
        using A=AlgorithmDispatch;
        if(access_.phase!=34||!tag_mode(owner)||d.specifier.kind!=DeclSpecKind::Class)return false;
        if(alg_.next==A::Empty&&owner==access_.owner)return algorithm_empty(d);
        if(alg_.next==A::Identity&&owner==access_.detail)return algorithm_identity(d);
        if(owner==access_.detail&&((alg_.next>=A::Find&&alg_.next<=A::Count)||
           (alg_.next>=A::Sort&&alg_.next<=A::Transform)))return algorithm_operator(d,nullptr);
        return false;
    }
    bool algorithm_declaration(const TemplateDecl& t,const Scope* owner) {
        using A=AlgorithmDispatch;
        if(access_.phase!=34||!tag_mode(owner)||!t.declaration||t.kind!=DeclKind::Template||!t.parameters||
           TemplateConstraint(t)||!step(t.location))return false;
        if(alg_.next==A::Output&&owner==access_.owner&&t.declaration->kind==DeclKind::Class)
            return algorithm_output(t);
        if(alg_.next==A::Alias&&owner==access_.owner&&t.declaration->kind==DeclKind::Alias)
            return algorithm_alias(t);
        if(owner!=access_.detail)return false;
        if(alg_.next==A::Readable&&t.declaration->kind==DeclKind::Concept)return algorithm_readable(t);
        if(alg_.next==A::Test&&t.declaration->kind==DeclKind::Class)
            return algorithm_operator(static_cast<const ClassDecl&>(*t.declaration),&t);
        if((alg_.next==A::Choice||(alg_.next>=A::Callable&&alg_.next<=A::ThroughPointer))&&
           t.declaration->kind==DeclKind::Function)return algorithm_projection(t);
        return false;
    }
    bool algorithm_overloads(const FunctionEntity* const* expected,unsigned count) {
        if(!expected[0])return false;
        const auto* slot=graph_.names.find(access_.detail,expected[0]->name);
        unsigned seen=0;
        if(!slot||slot->type||slot->tag)return false;
        for(auto* link=slot->functions;link;link=link->next) {
            const auto* b=link->binding;
            const auto* f=function(b);
            if(!f||f->owner!=access_.detail||b->introduced_by_using||b->hidden||b->invisible||
               b->ordinal!=f->definition_ordinal||!same_type(f->type,b->type))return false;
            unsigned i=0;
            while(i<count&&expected[i]!=f)++i;
            if(i==count||(seen&(1u<<i)))return false;
            seen|=1u<<i;
        }
        return seen==(1u<<count)-1;
    }
    bool algorithm_finish() {
        if(!alg_.next)return true;
        if(alg_.next!=AlgorithmDispatch::Objects+9||!alg_.alias||alg_.alias->head->alias_requests!=1||
           !alg_.quantifier||!alg_.strip||!alg_.value||
           !algorithm_overloads(&alg_.choose,1)||!algorithm_overloads(alg_.project,3))return false;
        for(const auto* f:alg_.calls)if(!f)return false;
        return true;
    }

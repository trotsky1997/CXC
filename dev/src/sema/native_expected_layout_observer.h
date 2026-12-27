// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sema/semantic_unit.h"
#include "sema/expression_facts.h"
#include "sema/conversions.h"
#include "sema/function_records.h"
#include "sema/template_records.h"
#include "sema/native_expected_projection_plan.h"
#include <array>
#include <vector>
namespace sema {
// Unit-local source identity only; capture numeric lowered identity while
// this exact semantic graph lives. No layout request or semantic mutation.
struct NativeExpectedLayoutSource {
    const char* error="no-provider-layout-source";
    const VariableEntity* variable=nullptr;
    std::array<uint64_t,6> values{};
    uint32_t location=UINT32_MAX;
    bool observed()const{return error==nullptr;}
};
template<class BindingCheck,class TypeCheck,class Same,class WrittenCheck>
NativeExpectedLayoutSource ObserveNativeExpectedLayoutCore(
        const SemanticGraph& graph,const syntax::SimpleDecl& s,const syntax::InitDeclarator& i,
        const Scope* lexical,const std::array<const ClassEntity*,3>& actual,const Type* scalar,
        BindingCheck&& binding_check,TypeCheck&& type_check,Same&& same,WrittenCheck&& written_check) {
    using namespace syntax;
    const auto fail=[](const char* why){NativeExpectedLayoutSource r;r.error=why;return r;};
    if(!lexical||lexical!=graph.global||s.attributes||s.decomposition||s.declarators.size!=1||
           !i.declarator||!i.declared||i.declared->kind!=BindingKind::Variable||
           !i.declared->entity||i.declared->entity->kind!=EntityKind::Variable||
           !i.initializer||i.initializer->kind!=InitializerKind::Assign||i.initializer->array_copy||
           !i.initializer->expression||i.initializer->expression->kind!=ExprKind::BracedInit)return fail("layout-declaration");
        const auto* b=i.declared;const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* ty=v->type;
        if(!b->name||b->declared_in!=lexical||v->owner!=lexical||!binding_check(b)||
           !v->defined||!v->c_linkage||v->internal_linkage||v->is_thread_local||v->member||
           v->is_mutable||v->is_static||v->is_inline||v->constructor||v->initializer_pending||
           v->alignment_request||v->templ||v->uninitialized||v->throwing_initializer||
           !ty||ty->kind!=TypeKind::Array||ty->bound!=6||ty->function_cv||ty->owner||
           ty->runtime_array()||ty->c_variably_modified||!type_check(ty)||
           !ty->element||ty->element->cv!=kConst||
           !same(ty->element->unqualified,scalar))return fail("layout-declaration");
        const auto* entry=graph.names.find(lexical,b->name);
        const auto* attrs=graph.symbol_attributes(v);
        if(!entry||entry->value!=b||graph.asm_label(v)||(attrs&&(attrs->weak||attrs->used||attrs->section))||
           graph.object_alias_index.find(v)!=PointerMap::kMissing)return fail("layout-declaration");
        const auto& list=static_cast<const BracedInitList&>(*i.initializer->expression);
        if(list.elements.size!=6||list.designators||list.has_c_designators||list.union_member||list.result_source)return fail("layout-declaration");
        std::array<uint64_t,6> values{};
        for(unsigned j=0;j<6;++j) {
            const auto* cls=actual[j/2];
            const auto* e=list.elements[j];
            if(!cls||!cls->complete||cls->layout!=FactState::Done||!cls->size||!cls->alignment||
               !e||!e->facts)return fail("layout-query");
            // Actual sizeof and alignof are distinct syntax node kinds.
            // Admit only their genuine type-id operands; no arbitrary
            // expression query or runtime evaluation is permitted.
            const TypeId* written=nullptr;
            if(j%2) {
                if(e->kind!=ExprKind::TypeTrait)return fail("layout-query-order");
                const auto& query=static_cast<const TypeTraitExpr&>(*e);
                if(query.keyword!=TokenKind::KW_ALIGNOF||!query.type||query.operand)return fail("layout-query");
                written=query.type;
            }else {
                if(e->kind!=ExprKind::Sizeof)return fail("layout-query-order");
                const auto& query=static_cast<const SizeofExpr&>(*e);
                if(!query.type||query.operand)return fail("layout-query");
                written=query.type;
            }
            const auto* f=e->facts;
            const auto* obs=graph.expected_alternative_observations.layout(e);
            const auto value=j%2?cls->alignment:cls->size;
            if(!written_check(written,j/2,cls)||
               !obs||obs->owner!=cls||!same(obs->operand,cls->type)||obs->bits!=value||
               !same(obs->result,scalar)||
               f->category!=ValueCategory::PRValue||f->entity||f->value!=value||
               !same(f->type,obs->result))return fail("layout-query");
            if(const auto* cv=f->conversion) {
                if(cv->form!=ConversionForm::Standard||cv->rank!=ConversionRank::Exact||
                   cv->first!=LvalueTransform::None||cv->second!=ValueConversion::None||
                   cv->constructor||cv->argument||cv->after||cv->ambiguous||cv->temporary||
                   !cv->target||!cv->result||
                   !same(cv->target->unqualified,obs->result)||!same(cv->result->unqualified,obs->result))return fail("layout-query");
            }
            values[j]=value;
        }
    return {nullptr,v,values,s.location};
}

inline NativeExpectedLayoutSource ObserveNativeExpectedProviderLayout(
        const syntax::TranslationUnit& tree,const SemanticGraph& graph,
        const NativeExpectedProviderPlan& plan) {
    using namespace syntax;
    const auto fail=[](const char* why){NativeExpectedLayoutSource r;r.error=why;return r;};
    const auto same=[](const Type* a,const Type* b){
        return a&&b&&a->canonical&&b->canonical&&a->dependence!=2&&b->dependence!=2&&a->canonical==b->canonical;
    };
    const auto binding=[&](const Binding* b){return b&&b->entity&&!b->dependent&&same(b->type,b->entity->type);};
    const auto class_entity=[](const Entity* e)->const ClassEntity*{
        return e&&e->kind==EntityKind::Class?static_cast<const ClassEntity*>(e):nullptr;
    };
    const auto* result=plan.returns[0].result;
    const auto* scalar=plan.returns[0].parameter?plan.returns[0].parameter->type:nullptr;
    if(!result||!scalar||scalar->kind!=TypeKind::Fundamental||scalar->cv||
       scalar->target!=target_model::Target::Linux||scalar->fundamental!=FundamentalType::UnsignedLongInt||
       FundamentalTypeSize(scalar->fundamental,scalar->target)!=8)return fail("layout-provider-identity");
    const ClassEntity* unexpected=nullptr;const ClassEntity* record=nullptr;
    unsigned error_rows=0,value_rows=0;
    for(const auto& r:plan.returns) {
        if(!r.function||!r.statement||!r.parameter||!same(r.parameter->type,scalar)||r.result!=result)
            return fail("layout-provider-identity");
        if(r.inner) {
            const auto* u=r.inner->owner?class_entity(r.inner->owner->entity):nullptr;
            const auto* e=r.active?ClassOf(r.active->type):nullptr;
            if(!u||!e||(unexpected&&unexpected!=u)||(record&&record!=e))return fail("layout-provider-identity");
            unexpected=u;record=e;++error_rows;
        }else ++value_rows;
    }
    if(error_rows!=2||value_rows!=1||!unexpected||!record)return fail("layout-provider-identity");
    const std::array<const ClassEntity*,3> actual{result,unexpected,record};
    const auto type_check=[](const Type* t){return t&&t->canonical&&t->dependence!=2&&!t->cv;};
    const auto type_name=[](const TypeId* t)->const Name*{
        if(!t||t->specifiers.size!=1||t->specifiers[0].kind!=DeclSpecKind::Name)return nullptr;
        const auto* x=t->declarator;
        if(x&&(!x->abstract||x->name||x->nested||!x->pointers.empty()||!x->suffixes.empty()||x->attributes||
               x->pack!=PackPosition::None||x->c_prototype_star||x->c_nested_type_attributes))return nullptr;
        return t->specifiers[0].name;
    };
    const auto qualified_namespace=[&](const Name* n)->const Scope* {
        if(!n||n->global||n->dependent_qualifier||n->typename_keyword||n->components.size!=2)return nullptr;
        const auto& first=n->components[0];const auto& last=n->components[1];
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||first.has_arguments||
           last.kind!=NameComponentKind::Identifier||last.template_keyword)return nullptr;
        const auto* entry=graph.names.find(graph.global,first.identifier);const auto* b=entry?entry->type:nullptr;
        if(!b||b->kind!=BindingKind::Namespace||!b->entity||b->entity->kind!=EntityKind::Namespace||
           b->declared_in!=graph.global||b->entity->owner!=graph.global||b->entity->name!=first.identifier)return nullptr;
        const auto* ns=static_cast<const NamespaceEntity*>(b->entity);
        return ns->scope&&ns->scope->entity==ns&&ns->scope->parent==graph.global?ns->scope:nullptr;
    };
    const Binding* result_alias=nullptr;
    const auto record_name=[&](const Name* n,const ClassEntity* cls){
        const auto* ns=qualified_namespace(n);if(!ns||n->last().has_arguments)return false;
        const auto* entry=graph.names.find(ns,n->last().identifier);const auto* b=entry?entry->type:nullptr;
        return binding(b)&&b->kind==BindingKind::Type&&b->entity==cls&&cls->owner==ns&&b->declared_in==ns;
    };
    const auto written=[&](const TypeId* type,unsigned index,const ClassEntity* cls){
        const auto* n=type_name(type);const auto* ns=qualified_namespace(n);
        if(!ns||!cls)return false;
        const auto* entry=graph.names.find(ns,n->last().identifier);if(!entry)return false;
        if(index==0) {
            const auto* b=entry->type;
            if(n->last().has_arguments||!binding(b)||b->kind!=BindingKind::TypeAlias||
               b->declared_in!=ns||b->entity->owner!=ns||b->introduced_by_using||
               !same(b->type,cls->type)||(result_alias&&result_alias!=b))return false;
            result_alias=b;return true;
        }
        if(index==2)return record_name(n,cls);
        const auto* primary=cls->templ?cls->templ->pattern:nullptr;
        if(index!=1||!primary||primary->owner!=ns||!entry->tag||!IsClassTemplate(entry->tag)||
           entry->tag->entity!=primary||!n->last().has_arguments||n->last().arguments.size!=1)return false;
        const auto& arg=n->last().arguments[0];const Name* name=nullptr;
        if(arg.pack)return false;
        if(arg.type&&!arg.expression)name=type_name(arg.type);
        else if(!arg.type&&arg.expression&&arg.expression->kind==ExprKind::Id)name=static_cast<const IdExpr*>(arg.expression)->name;
        return record_name(name,record);
    };
    // Only global declarations and actual linkage nests; never walk
    // arbitrary class bodies or trigger a semantic lookup/instantiation.
    std::vector<const Decl*> work;
    for(const auto* d:tree.declarations)work.push_back(d);
    NativeExpectedLayoutSource out;unsigned count=0,visited=0;
    while(!work.empty()) {
        const auto* d=work.back();work.pop_back();
        if(!d||++visited>131072)return fail("layout-source-budget");
        if(d->kind==DeclKind::Linkage) {
            for(const auto* nested:static_cast<const LinkageDecl&>(*d).declarations)work.push_back(nested);
            continue;
        }
        if(d->kind!=DeclKind::Simple)continue;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        for(const auto& i:s.declarators) {
            if(!i.declared||!i.declared->entity||i.declared->entity->kind!=EntityKind::Variable)continue;
            const auto* v=static_cast<const VariableEntity*>(i.declared->entity);const auto* ty=v->type;
            if(v->owner!=graph.global||!v->c_linkage||!ty||ty->kind!=TypeKind::Array||
               ty->bound!=6||!ty->element||!same(ty->element->unqualified,scalar))continue;
            if(++count!=1)return fail("duplicate-provider-layout-source");
            result_alias=nullptr;
            out=ObserveNativeExpectedLayoutCore(graph,s,i,graph.global,actual,scalar,binding,type_check,same,written);
        }
    }
    return out;
}
} // namespace sema

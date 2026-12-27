// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sema/analyzer.h"
#include "sema/native_expected_projection_plan.h"
#include "sema/semantic_unit.h"
#include "sema/expression_facts.h"
#include "syntax/ast.h"
#include <array>
#include <vector>

namespace sema {
// This is a source-local demand accounting observation, never a body,
// lowering, ownership, or final admission certificate. The caller must
// pass the successful whole source plan and complete checked definitions
// from this live graph. No semantic pointer is retained in the result.
struct NativeStrictGroupedExpectedRuntime {
    const char* error="no-expected-source-plan";
    unsigned source_definitions=0,roles=0,external_providers=0,root_demands=0,
        member_demands=0,distinct_demands=0,lists=0,guard_trap_edges=0;
    bool observed() const {return error==nullptr;}
};

inline NativeStrictGroupedExpectedRuntime observe_grouped_expected_runtime(
        const SemanticGraph& graph,const Analyzer& analyzer,
        const std::vector<const FunctionEntity*>& definitions,
        const NativeExpectedProviderPlan* provider,const NativeExpectedProjectionPlan* caller) {
    NativeStrictGroupedExpectedRuntime out;
    const auto fail=[&](const char* error){out.error=error;return out;};
    if(bool(provider)==bool(caller))return fail("exactly-one-source-role");
    if(!analyzer.explicit_instantiations().empty()||!analyzer.explicit_class_instantiations().empty()||
       analyzer.argument_demand_head(nullptr))return fail("additional-semantic-root");
    enum class Role : unsigned { definition,external,constructor,getter,copy,destructor };
    struct Row {const FunctionEntity* function=nullptr;Role role=Role::definition;bool seen=false;};
    std::array<Row,32> rows{};
    unsigned count=0;
    std::array<const FunctionEntity*,2> active_getters{};
    unsigned active_count=0;
    const auto find=[&](const FunctionEntity* f){
        unsigned i=0;while(i<count&&rows[i].function!=f)++i;return i;
    };
    const auto add=[&](const FunctionEntity* f,Role role) {
        if(!f||f->kind!=EntityKind::Function||f->deleted||f->is_virtual||f->noexcept_pending||
           !f->type||!f->type->canonical||f->type->canonical->kind!=TypeKind::Function||
           f->type->canonical->variadic)return false;
        const bool imported=role==Role::external;
        if(imported?f->defined:!f->defined)return false;
        if(role==Role::definition||imported) {
            if(f->member||f->constructor||f->destructor||f->templated||f->instantiated||
               f->internal_linkage||f->default_arguments)return false;
        } else if(!f->member)return false;
        if((role==Role::constructor&&!f->constructor)||
           (role==Role::getter&&(f->constructor||f->destructor))||
           (role==Role::copy&&(!f->constructor||!f->trivial))||
           (role==Role::destructor&&(!f->destructor||!f->trivial||!f->nothrow)))return false;
        const auto i=find(f);
        if(i<count)return rows[i].role==role;
        if(count==rows.size())return false;
        rows[count++]={f,role,false};return true;
    };
    if(provider) {
        unsigned error_returns=0;
        for(const auto& r:provider->returns) {
            if(!r.function||find(r.function)!=count||!r.statement||!r.parameter||
               !r.result||!r.value||!add(r.function,Role::definition)||
               !add(r.outer,Role::constructor))return fail("provider-source-role");
            if(r.enumerator) {
                if(!add(r.inner,Role::constructor)||!add(r.getter,Role::getter)||
                   !add(r.copy,Role::copy)||!add(r.dtors[3],Role::destructor))
                    return fail("provider-error-source-role");
                ++error_returns;
            }else if(r.inner||r.getter||r.copy||r.dtors[3])return fail("provider-value-source-role");
            for(unsigned i=0;i<3;++i)if(!add(r.dtors[i],Role::destructor))
                return fail("provider-cleanup-source-role");
        }
        if(error_returns!=2)return fail("provider-source-alternatives");
    } else {
        const auto* root=caller->reads[0].function;
        if(!add(root,Role::definition))return fail("caller-source-role");
        std::array<const VariableEntity*,4> owners{};
        std::array<unsigned,4> leaves{};
        for(const auto& r:caller->reads) {
            if(r.function!=root||!r.owner||!r.leaf||!r.lexical_initializer||!r.lexical_scope||
               r.lexical_ordinal>=owners.size()||r.guard_bit>1||
               !add(r.callee,Role::external)||!add(r.getter,Role::getter)||
               !add(r.boolean_getter,Role::getter))return fail("caller-source-read-role");
            if(r.getter==r.boolean_getter)return fail("caller-active-getter-identity");
            bool getter_seen=false;
            for(unsigned i=0;i<active_count;++i)if(active_getters[i]==r.getter)getter_seen=true;
            if(!getter_seen) {
                if(active_count==active_getters.size())return fail("caller-active-getter-count");
                active_getters[active_count++]=r.getter;
            }
            auto& owner=owners[r.lexical_ordinal];
            if(owner&&owner!=r.owner)return fail("caller-source-owner");
            owner=r.owner;
            ++leaves[r.lexical_ordinal];
            for(const auto* d:r.lexical_dtors)if(!add(d,Role::destructor))
                return fail("caller-cleanup-source-role");
        }
        if(active_count!=active_getters.size())return fail("caller-active-getter-count");
        for(unsigned i=0;i<owners.size();++i) {
            if(!owners[i]||!leaves[i]||leaves[i]>2)return fail("caller-source-owner-coverage");
            for(unsigned j=0;j<i;++j)if(owners[i]==owners[j])return fail("caller-source-owner-duplicate");
        }
    }
    out.roles=count;
    for(unsigned i=0;i<count;++i) {
        out.source_definitions+=rows[i].role==Role::definition;
        out.external_providers+=rows[i].role==Role::external;
    }
    if(out.source_definitions!=(provider?3u:1u)||out.external_providers!=(provider?0u:3u)||
       definitions.size()!=out.source_definitions)return fail("whole-source-definition-coverage");
    for(unsigned i=0;i<definitions.size();++i) {
        const auto j=find(definitions[i]);
        if(j==count||rows[j].role!=Role::definition)return fail("whole-source-definition-identity");
        for(unsigned k=0;k<i;++k)if(definitions[i]==definitions[k])return fail("duplicate-source-definition");
    }
    // Always-emitted ordinary bodies contribute to root_demands. Inline
    // member bodies have their own list. Audit actual lists once, bounded
    // by the exact source role set, not by names or inferred call counts.
    std::array<const DemandList*,512> visited{};
    unsigned nodes=0;
    std::array<bool,2> guard_seen{};
    const FunctionEntity* guard_builtin=nullptr;
    // The successful projection plan already checks active_method's
    // complete exact getter body, including its guarded direct Trap.
    // Rebind each actual demand to that exact typed CallExpr. This is
    // an edge observation only, never a general admitted function or
    // permission to reach the builtin. Normal guarded activity and
    // physical proof remain independent obligations.
    const auto guard_trap=[&](const FunctionEntity* owner,const FunctionEntity* f)->const char* {
        if(!caller||!owner||!f||f->builtin!=BuiltinFunction::Trap)return "unknown-runtime-demand-identity";
        unsigned i=0;while(i<active_count&&active_getters[i]!=owner)++i;
        if(i==active_count)return "trap-demand-outside-active-getter";
        if(guard_seen[i])return "duplicate-active-getter-trap-demand";
        const auto* ft=f->type?f->type->canonical:nullptr;
        if(f->defined||f->body||f->member||f->demands||!ft||ft->kind!=TypeKind::Function||
           ft->variadic||ft->param_count||!ft->element||ft->element->kind!=TypeKind::Fundamental||
           ft->element->fundamental!=FundamentalType::Void)return "active-getter-trap-signature";
        if(!owner->body||!owner->body->body||owner->body->body->items.size!=2)
            return "active-getter-trap-body";
        const auto* stmt=owner->body->body->items[0];
        if(!stmt||stmt->kind!=syntax::StmtKind::If)return "active-getter-trap-body";
        const auto* branch=static_cast<const syntax::IfStmt*>(stmt);
        if(!branch->then_branch||branch->then_branch->kind!=syntax::StmtKind::Expression||branch->else_branch)
            return "active-getter-trap-body";
        const auto* expr=static_cast<const syntax::ExpressionStmt*>(branch->then_branch)->expression;
        if(!expr||expr->kind!=syntax::ExprKind::Call||!expr->facts||
           !(expr->facts->flags&kDirectCall)||expr->facts->entity!=f||
           !static_cast<const syntax::CallExpr*>(expr)->arguments.empty())return "active-getter-trap-call-identity";
        if(guard_builtin&&guard_builtin!=f)return "active-getter-trap-builtin-identity";
        guard_builtin=f;guard_seen[i]=true;++out.guard_trap_edges;
        return nullptr;
    };
    const auto audit=[&](const DemandList* node,const FunctionEntity* owner)->const char* {
        if(node)++out.lists;
        while(node) {
            if(nodes==visited.size())return "source-demand-budget";
            for(unsigned i=0;i<nodes;++i)if(visited[i]==node)return "duplicate-or-cyclic-source-demand";
            visited[nodes++]=node;
            if(!node->function)return "missing-runtime-demand-identity";
            const auto i=find(node->function);
            if(i==count) {
                if(!node->call)return "noncall-runtime-demand";
                if(const auto* error=guard_trap(owner,node->function))return error;
                ++out.member_demands;node=node->next;continue;
            }
            if(!node->call)return "noncall-runtime-demand";
            if(rows[i].role==Role::definition)return "unexpected-source-definition-call";
            if(!rows[i].seen){rows[i].seen=true;++out.distinct_demands;}
            if(!owner)++out.root_demands;else ++out.member_demands;
            node=node->next;
        }
        return nullptr;
    };
    if(const auto* error=audit(graph.root_demands,nullptr))return fail(error);
    for(unsigned i=0;i<count;++i) {
        const auto* f=rows[i].function;
        if(analyzer.argument_demand_head(f))return fail("additional-semantic-function-root");
        if(const auto* error=audit(f->demands,f))return fail(error);
    }
    if(caller&&out.guard_trap_edges!=active_getters.size())return fail("missing-active-getter-trap-demand");
    // Trivial copy/destruction may have no material demand. A nontrivial
    // selected runtime role must actually occur in the live demand graph.
    for(unsigned i=0;i<count;++i)if(rows[i].role!=Role::definition&&
        !rows[i].function->trivial&&!rows[i].seen)return fail("missing-selected-runtime-demand");
    out.error=nullptr;return out;
}
} // namespace sema

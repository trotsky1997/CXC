// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "sema/editor_walk.h"
#include "sema/native_definition_facts.hpp"
#include "sema/native_typed_facts.h"

#include <unordered_set>

namespace sema::native_impact_detail {

// No type interner or expression payloads. This observer cannot serve as
// a full typed report or a safety certificate.
class Impact final : public EditorWalkVisitor {
    static constexpr uint32_t max_nodes=16384,max_functions=256,max_calls=512;
    std::unordered_map<const Entity*,uint32_t> functions_;
    std::vector<const Entity*> ordered_;
    std::unordered_set<const syntax::Expr*> calls_;
    bool exceeded_=false;
public:
    void binding(const Binding& binding,uint32_t) override {
        const auto* entity=binding.entity;
        if(!entity||entity->kind!=EntityKind::Function||functions_.count(entity))return;
        if(ordered_.size()>=max_functions){exceeded_=true;return;}
        functions_.emplace(entity,static_cast<uint32_t>(ordered_.size()+1));
        ordered_.push_back(entity);
    }
    void expression(const syntax::Expr& expr) override {
        if(!expr.facts||!(expr.facts->flags&kDirectCall))return;
        if(calls_.size()>=max_calls&&!calls_.count(&expr)){exceeded_=true;return;}
        calls_.insert(&expr);
    }
    void write(std::ostream& out,const syntax::SyntaxUnit& unit,const SemanticGraph* graph,
               NativeTypedFactsWork& work) {
        using editor_dump_detail::WriteString;
        const auto scan=WalkEditorFacts(unit.tree(),*this,{max_nodes});
        const bool bounded=scan.complete&&!exceeded_;
        work.walk_nodes=scan.visited;
        work.direct_calls=calls_.size();
        work.entity_rows=ordered_.size();
        work.dependencies=unit.dependency_headers(true).size();
        out<<",\"work\":{\"walkNodes\":"<<work.walk_nodes
           <<",\"directCalls\":"<<work.direct_calls<<",\"entityRows\":"<<work.entity_rows
           <<",\"dependencies\":"<<work.dependencies<<",\"truncated\":"<<(bounded?"false":"true")
           <<"},\"entities\":[";
        // IDs only join this invocation's entities to definitionFacts.
        bool first=true;
        for(const auto* entity:ordered_) {
            const auto* fn=static_cast<const FunctionEntity*>(entity);
            if(!first)out<<',';
            first=false;
            out<<"{\"kind\":\"function\",\"id\":"<<functions_.at(entity)<<",\"name\":";
            if(fn->name&&fn->name->length<=128)
                WriteString(out,std::string(fn->name->spelling,fn->name->length));
            else out<<"null";
            out<<",\"defined\":"<<(fn->defined?"true":"false")<<'}';
        }
        out<<']';
        if(!bounded) {
            out<<",\"definitionFacts\":{\"schema\":\"cxc.native-definition-facts.v1\","
                   "\"scope\":\"ordinary-scalar-functions-v1\",\"complete\":false,"
                   "\"fallbackReasons\":[\"observation-budget\"],"
                   "\"definitions\":[],\"overloadSets\":[],\"calls\":[]}";
            return;
        }
        native_definition_detail::Definitions(unit,graph,functions_).write(out,false,work.direct_calls);
    }
};
} // namespace sema::native_impact_detail

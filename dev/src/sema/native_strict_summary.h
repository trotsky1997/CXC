// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sema/semantic_unit.h"
#include "lex/identifier_table.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
namespace sema {
// In-process only: never constructed from BMI, JSON or an object input.
// Source graph arenas are independent between TUs; retain ABI-compatible
// canonical shape and exact emitted Program identity, not stale pointers.
struct NativeStrictSummarySet {
    struct Signature {
        uint8_t result=0;
        std::vector<uint8_t> parameters;
        bool nothrow=false;
        bool operator==(const Signature&) const=default;
    };
    struct Function {uint32_t symbol,unit;std::string name;Signature signature;};
    struct Edge {uint32_t caller,callee;};
    std::vector<Function> functions;
    std::vector<Edge> edges;
    std::unordered_map<std::string,uint32_t> external;
    std::unordered_map<uint32_t,uint32_t> ids;
    // Temporary, exact imported entities from the current live semantic graph.
    // Null preserves the ordinary S20 combined source contract.
    const std::unordered_set<const FunctionEntity*>* admitted_module_bindings=nullptr;
    size_t units=0,cross_edges=0,reuses=0,borrow_params=0,borrow_args=0,borrow_forward=0,borrow_reads=0;
    static uint8_t type_tag(const Type* t,bool result=false) {
        if(!t || t->dependence==2 || t->target!=target_model::Target::Linux)return 255;
        if(t->kind==TypeKind::LValueReference && !result && !t->cv && t->element &&
           t->element->cv==kConst) {
            const auto tag=type_tag(t->element,true);
            return tag>=1&&tag<=3?uint8_t(tag+4):255;
        }
        if(t->kind!=TypeKind::Fundamental || (t->cv&~kConst))return 255;
        switch(t->fundamental){
        case FundamentalType::Void:return result?0:255;
        case FundamentalType::Int:return 1;
        case FundamentalType::UnsignedInt:return 2;
        case FundamentalType::Bool:return 3;
        default:return 255;
        }
    }
    static bool signature(const FunctionEntity& f,Signature& sig) {
        const auto* t=f.type?f.type->canonical:nullptr;
        if(!t||t->kind!=TypeKind::Function||t->variadic||t->param_count>64||f.member||
           f.templated||f.instantiated||f.is_inline||f.is_constexpr||f.is_consteval||f.default_arguments||
           f.naked||f.noreturn||f.overloadable||f.noexcept_pending)return false;
        sig.result=type_tag(t->element,true); if(sig.result==255)return false;
        sig.nothrow=f.nothrow;
        for(uint32_t i=0;i<t->param_count;++i){const auto tag=type_tag(t->params[i]);if(tag==255)return false;sig.parameters.push_back(tag);}
        return true;
    }
    static bool external_name(const FunctionEntity& f,const SemanticGraph& graph,std::string& name) {
        if(!f.c_linkage||f.internal_linkage||!f.owner||f.owner->kind!=ScopeKind::Namespace||f.owner->parent||
           !f.name||graph.asm_label(&f)||graph.object_alias_index.find(&f)!=PointerMap::kMissing)return false;
        auto* attributes=graph.symbol_attributes(&f);
        if(attributes&&attributes->weak)return false;
        name.assign(f.name->spelling,f.name->length);
        return !name.empty();
    }
    bool match_external(const FunctionEntity& f,const SemanticGraph& graph) const {
        std::string name; Signature sig;
        if((admitted_module_bindings&&!admitted_module_bindings->count(&f))||f.defined||!external_name(f,graph,name)||!signature(f,sig))return false;
        auto it=external.find(name);
        return it!=external.end() && functions[it->second].signature==sig;
    }
    bool add(const FunctionEntity& f,const SemanticGraph& graph,uint32_t symbol,const std::string& name) {
        Signature sig; if(functions.size()>=4096 || !signature(f,sig) || ids.count(symbol))return false;
        const auto id=static_cast<uint32_t>(functions.size());
        std::string ext;
        if(external_name(f,graph,ext) && (ext!=name||!external.emplace(ext,id).second))return false;
        ids.emplace(symbol,id); functions.push_back({symbol,uint32_t(units),name,std::move(sig)});return true;
    }
    bool edge(uint32_t caller,uint32_t callee) {
        const auto a=ids.find(caller),b=ids.find(callee);
        if(edges.size()>=65536||a==ids.end()||b==ids.end())return false;
        edges.push_back({caller,callee});
        if(functions[a->second].unit!=functions[b->second].unit)++cross_edges;
        ++reuses;return true;
    }
};
}

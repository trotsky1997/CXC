// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/entity_records.h"
#include "sema/semantic_unit.h"
#include "syntax/syntax_unit.h"
#include <cassert>
#include <cstring>
#include <iostream>

int main(int argc,char**argv) {
    assert(argc==2);
    PreprocessorOptions options;
    options.cxx_edition=23;
    options.strict=true;
    syntax::SyntaxUnit unit(options,argv[1]);
    assert(unit.parse());
    sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
    sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Types);
    analyzer.set_source_language(options);
    analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
    analyzer.set_source_positions(&unit.positions());
    analyzer.analyze(unit.tree());
    auto find=[&](sema::Scope* scope,const char* name) {
        auto* id=unit.identifiers().intern(name,std::strlen(name));
        auto result=graph.names.qualified(scope,id,sema::LookupFilter::Ordinary);
        assert(result.found()&&!result.ambiguous);
        return result.binding;
    };
    const auto* left=static_cast<const sema::NamespaceEntity*>(find(graph.global,"left")->entity);
    const auto* alias=static_cast<const sema::NamespaceAliasEntity*>(find(graph.global,"stable")->entity);
    const auto* right=static_cast<const sema::NamespaceEntity*>(find(graph.global,"right")->entity);
    const auto* join=static_cast<const sema::NamespaceEntity*>(find(graph.global,"join")->entity);
    assert(alias->target==left);
    assert(find(graph.global,"Tag")->entity==find(left->scope,"Tag")->entity);
    assert(find(left->scope,"Tag")->entity!=find(right->scope,"Tag")->entity);
    auto* integer=find(left->scope,"I")->type;
    assert(integer==find(graph.global,"Alias")->type && integer->canonical==integer);
    assert(integer!=find(right->scope,"I")->type);
    auto* ptr=find(graph.global,"Ptr")->type;
    assert(ptr==find(left->scope,"P")->type && ptr->kind==sema::TypeKind::Pointer);
    assert(ptr->element->unqualified==integer && (ptr->element->cv&sema::kConst)!=0);
    auto* ref=find(graph.global,"Ref")->type;
    assert(ref==find(left->scope,"L")->type && ref->kind==sema::TypeKind::LValueReference);
    auto* arr=find(graph.global,"Arr")->type;
    assert(arr->kind==sema::TypeKind::Array && arr->bound==4 &&
           arr->element->unqualified==integer && (arr->element->cv&sema::kConst)!=0);
    auto* x=find(graph.global,"first")->entity;
    assert(x->type==integer);
    assert(find(join->scope,"I")->entity==find(left->scope,"I")->entity);
    assert(find(graph.global,"joined")->entity->type==integer);
    const auto pool=graph.types.size();
    const auto requests=graph.types.intern_requests(),hits=graph.types.intern_hits();
    const auto lookups=graph.names.lookups();
    for(int i=0;i<256;++i) {
        assert(graph.types.pointer(ptr->element)==ptr);
        assert(find(join->scope,"I")->entity==find(left->scope,"I")->entity);
    }
    assert(graph.types.size()==pool);
    assert(graph.types.intern_requests()==requests+256 && graph.types.intern_hits()==hits+256);
    assert(graph.names.lookups()==lookups+512);
    assert(graph.types.intern_requests()==graph.types.size()+graph.types.intern_hits());
    assert(graph.types.intern_probes()>=graph.types.intern_requests());
    assert(graph.names.name_find_probes()>=graph.names.name_find_calls()-graph.names.name_find_fast_misses());
    assert(graph.names.namespace_visits()>=256);
    Arena target_arena;
    sema::TypeTable target(target_arena,false,target_model::Target::I386Linux);
    assert(target.fundamental_size(FundamentalType::Int)==target.fundamental_size(FundamentalType::LongInt));
    assert(target.fundamental(FundamentalType::Int)!=target.fundamental(FundamentalType::LongInt));
    assert(target.fundamental(FundamentalType::Int)->canonical!=target.fundamental(FundamentalType::LongInt)->canonical);
    std::cout<<"Actual PA6 canonical alias/redeclaration, same spelling distinct entities, 256 type reuse / 512 lookup queries, I386 same width distinct types PASS\n";
}

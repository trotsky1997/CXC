// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>
namespace syntax {class SyntaxUnit;}
namespace lowir {struct Program;}
namespace sema {
struct Entity;
struct SemanticGraph;
struct NativeTypedImportOrigin {const Entity* entity=nullptr;std::string module;};
struct NativeTypedImport {std::string name,bmi;};
struct NativeTypedFactsWork {
    uint64_t walk_nodes=0,type_requests=0,type_rows=0,entity_requests=0,entity_rows=0;
    uint64_t declarations=0,expressions=0,conversions=0,direct_calls=0,template_instances=0,imported_entities=0,dependencies=0;
};
struct NativeTypedIndirectResult {
    std::string name,object;
    uint32_t symbol=0,signature=0,parameter_count=0,pass=0,alias=0,pointer_bytes=0;
    uint64_t object_bytes=0;
    bool definition=false,body=false,void_result=false,exclusive=false;
};
struct NativeTypedFactsReport {
    std::string source,safety,semantic_json,error;
    uint32_t edition=0;
    NativeTypedFactsWork work;
    uint64_t functions=0,blocks=0,instructions=0,symbols=0;
    bool collected=false,lowered=false,indirect_results_truncated=false;
    bool impact_only=false;
    std::vector<NativeTypedIndirectResult> indirect_results;
    bool complete() const{return collected&&lowered&&error.empty();}
    bool collect(const syntax::SyntaxUnit&,const std::string&,uint32_t,bool,
                 const std::vector<NativeTypedImport>& = {},const std::vector<NativeTypedImportOrigin>& = {},
                 const SemanticGraph* = nullptr);
    void observe_lowering(const lowir::Program&);
    bool write(std::ostream&) const;
};
void report_native_typed_facts_stats(std::ostream&,const std::string&,const NativeTypedFactsReport*);
}

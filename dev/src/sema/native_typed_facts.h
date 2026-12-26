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
struct NativeTypedImportOrigin {const Entity* entity=nullptr;std::string module;};
struct NativeTypedImport {std::string name,bmi;};
struct NativeTypedFactsWork {
    uint64_t walk_nodes=0,type_requests=0,type_rows=0,entity_requests=0,entity_rows=0;
    uint64_t declarations=0,expressions=0,conversions=0,direct_calls=0,template_instances=0,imported_entities=0,dependencies=0;
};
struct NativeTypedFactsReport {
    std::string source,safety,semantic_json,error;
    uint32_t edition=0;
    NativeTypedFactsWork work;
    uint64_t functions=0,blocks=0,instructions=0,symbols=0;
    bool collected=false,lowered=false;
    bool complete() const{return collected&&lowered&&error.empty();}
    bool collect(const syntax::SyntaxUnit&,const std::string&,uint32_t,bool,
                 const std::vector<NativeTypedImport>& = {},const std::vector<NativeTypedImportOrigin>& = {});
    void observe_lowering(const lowir::Program&);
    bool write(std::ostream&) const;
};
void report_native_typed_facts_stats(std::ostream&,const std::string&,const NativeTypedFactsReport*);
}

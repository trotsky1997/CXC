// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_module_import.h"
#include "sema/ordinary_module_interface.h"

namespace driver {
struct OrdinaryModuleRequest {
    std::string name,path;
    uint64_t bytes=0;
    size_t exports=0;
};
struct OrdinaryModuleAction {
    std::vector<OrdinaryModuleRequest> selected;
    std::vector<sema::OrdinaryModuleInterface> units;
    uint32_t edition=0;
    bool exceptions=false;
    bool load(const std::vector<NativeModuleImportMapping>&,
              syntax::OrdinaryModuleGraph&,const std::string& module,const std::string& source,
              NativeTuDependencyFacts*,std::string&);
    bool check(const std::vector<sema::OrdinaryModuleInterface>&,std::string&);
    bool publish(const std::string& stage,const std::string& bmi,const std::string& facts,
                 const std::string& object,uint64_t bytes,std::string&);
};

// Valid only for the two actions in a single process. No decoding API.
// The v1 module query sample and the output transaction are not inputs.
struct OrdinaryPrivateSnapshot {
    sema::OrdinaryPrivateProof proof;
    std::vector<sema::OrdinaryModuleInterface> interfaces;
    std::string source,raw,masked,inputs,tokens,probes,object;
    bool eligible=false;
};

struct OrdinaryModuleRecheck {
    OrdinaryPrivateSnapshot baseline,update;
    std::string name,reason;
    bool second=false,reused=false;
    OrdinaryPrivateSnapshot& active(){return second?update:baseline;}
    const sema::FunctionEntity* test(const OrdinaryModuleAction&,const syntax::OrdinaryModuleGraph&,
        const sema::OrdinaryModuleAnalysis&,const sema::SemanticGraph&,NativeTuDependencyFacts&,bool);
    void reject(const std::string&);
    bool stage(const std::string&,const std::string&,const std::vector<uint8_t>&,const NativeTuDependencyFacts&);
};
}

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
}

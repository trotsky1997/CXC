// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_module_bmi.h"
#include "sema/native_module_import.h"
#include <string>
#include <vector>
#include <iosfwd>
namespace syntax {struct ModuleIntentDocument;}
namespace driver {
class NativeModuleBatchRegistry;
inline constexpr uint32_t kNativeModuleImportLimit=32;
inline constexpr uint64_t kNativeModuleImportBytes=8*1024*1024;
struct NativeModuleImportMapping {std::string name,path;};
struct NativeModuleImportLoaded {
    std::string name,path;
    NativeModuleBmi bmi;
    const NativeModuleBmi* shared=nullptr;
    const NativeModuleBmi& metadata() const noexcept {return shared?*shared:bmi;}
    NativeModuleBmiWork work;
    uint32_t location=UINT32_MAX;
};
struct NativeModuleImportPlan {
    std::vector<NativeModuleImportLoaded> modules;
    std::vector<sema::NativeModuleImportSpec> specs;
    sema::NativeModuleImportResult semantic;
    std::vector<std::string> lowered_symbols;
    uint64_t requests=0,reuses=0,bytes=0,records=0;
    uint64_t physical_reads=0,physical_bytes=0,physical_records=0,batch_reuses=0;
    uint32_t edition=0;
};
bool load_native_module_imports(const syntax::ModuleIntentDocument&,
    const std::vector<NativeModuleImportMapping>&,uint32_t edition,
    NativeModuleImportPlan&,uint32_t& error_location,std::string& error,
    const NativeModuleBatchRegistry* batch=nullptr);
void write_native_module_import_facts(std::ostream&,const NativeModuleImportPlan&,
    const std::string& source,const std::string& object,uint64_t object_bytes);
}

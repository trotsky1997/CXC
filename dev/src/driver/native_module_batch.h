// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>
#include "preprocess/source/tu_dependency_facts.h"
namespace driver {
inline constexpr size_t kNativeModuleBatchUnitLimit=32;
inline constexpr size_t kNativeModuleBatchManifestLimit=256*1024;
struct NativeModuleBatchUnit {
    bool provider=false;
    std::string module,source,object,bmi,facts,safety;
    std::vector<std::string> imports;
    NativeTuDependencyFacts dependency_facts;
    uint64_t object_bytes=0,bmi_bytes=0,exports=0,import_requests=0,module_reuses=0,
        bmi_reuses=0,typed_bindings=0,imported_calls=0,elapsed_ns=0;
};
struct NativeModuleBatch {
    std::vector<NativeModuleBatchUnit> units;
    uint64_t manifest_bytes=0,path_checks=0;
    size_t providers=0;
};
bool read_native_module_batch(const std::string& manifest,const std::string& facts,
                              NativeModuleBatch&,std::string& error);
void write_native_module_batch_facts(std::ostream&,const NativeModuleBatch&,
    uint32_t edition,uint64_t actual_reads,uint64_t actual_records,uint64_t actual_bytes,uint64_t elapsed_ns);
}

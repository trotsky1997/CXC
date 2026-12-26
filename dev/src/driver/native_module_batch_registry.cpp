// SPDX-License-Identifier: Apache-2.0
#include "driver/native_module_batch_registry.h"
#include <utility>

namespace driver {
bool NativeModuleBatchRegistry::add(const std::string& name,const std::string& path,
                                    NativeModuleBmi&& decoded,NativeModuleBmiWork read,
                                    std::string& error) {
    error.clear();
    auto fail=[&](std::string reason){error=std::move(reason);return false;};
    if(!native_module_name(name)||decoded.module!=name||path.empty()||path=="-"||
       path.find('\0')!=std::string::npos)
        return fail("native module batch BMI identity does not match provider "+name);
    if((decoded.edition!=20&&decoded.edition!=23&&decoded.edition!=26&&decoded.edition!=29)||
       (edition_&&decoded.edition!=edition_))
        return fail("native module batch BMI edition does not match provider batch");
    if(modules_.contains(name)||paths_.contains(path))
        return fail("duplicate native module batch provider identity or BMI path");
    if(modules_.size()>=kNativeModuleBatchProviderLimit)
        return fail("native module batch provider budget exceeded");
    if(!read.bytes||read.bytes>kNativeModuleBmiByteLimit||read.bytes>kNativeModuleBatchBytes-bytes_||
       !read.records||read.records!=decoded.exports.size()||
       read.records>kNativeModuleBmiRecordLimit-records_||
       decoded.private_functions>kNativeModuleBmiRecordLimit-read.records||
       decoded.typed_declarations!=read.records+decoded.private_functions)
        return fail("native module batch BMI readback extent or export budget exceeded");
    std::set<std::string> incoming;
    // Each record's actual signature and source coordinate was checked by
    // decode_native_module_bmi. This pass only joins selected global C
    // definitions across independently verified provider documents.
    for(const auto& record:decoded.exports) {
        if(record.name.empty()||record.symbol!=record.name||symbols_.contains(record.symbol)||
           !incoming.insert(record.symbol).second)
            return fail("duplicate native module batch exported C symbol: "+record.symbol);
    }
    const auto edition=decoded.edition;
    modules_.emplace(name,NativeModuleBatchEntry{std::move(decoded),read,path});
    paths_.insert(path);
    symbols_.merge(incoming);
    edition_=edition;bytes_+=read.bytes;records_+=read.records;
    return true;
}

const NativeModuleBatchEntry* NativeModuleBatchRegistry::find(
        const std::string& name,const std::string& path,uint32_t edition,std::string& error)const {
    error.clear();
    const auto found=modules_.find(name);
    if(found==modules_.end())error="no retained native module BMI for "+name;
    else if(found->second.path!=path)error="native module batch BMI path does not match retained provider "+name;
    else if(found->second.bmi.edition!=edition)error="native module BMI edition does not match importer";
    else return &found->second;
    return nullptr;
}
}

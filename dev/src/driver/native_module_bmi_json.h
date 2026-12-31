// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native_module_bmi.h"
#include "../support/byte_output.h"
#include "../support/quoted_byte_runs.h"

namespace driver {
namespace native_module_json_detail {
using cxc::support::byte_output::write_report;
using cxc::support::byte_output::write_data;
template<class Sink>
bool quoted_bytes(Sink& sink,const char* value,std::size_t size) {
    auto emit=[&](const char* data,std::size_t count){return write_data(sink,data,count);};
    auto raw_high=[](std::size_t)->std::size_t{return 1;};
    // BMI v1 preserves raw high bytes and uses unicode escapes for every
    // ASCII control. No change to encoding or producer acceptance policy.
    return cxc::support::emit_quoted_bytes(emit,value,size,cxc::support::QuoteControls::unicode_all,raw_high);
}
template<class Sink>
bool quoted(Sink& sink,const std::string& value) {return quoted_bytes(sink,value.data(),value.size());}
// Exactly the existing five type-token spellings. Each literal's byte
// extent is explicit, not a C-string length scan per exported parameter.
template<class Sink>
bool quoted_type(Sink& sink,uint8_t t) {
    switch(t) {
    case 0:return quoted_bytes(sink,"void",4);
    case 1:return quoted_bytes(sink,"i32",3);
    case 2:return quoted_bytes(sink,"u32",3);
    case 3:return quoted_bytes(sink,"bool",4);
    default:return quoted_bytes(sink,"invalid",7);
    }
}
}
template<class Sink>
bool write_native_module_exports_json(Sink& sink,const std::vector<NativeModuleBmiRecord>& records) {
    using namespace native_module_json_detail;
    if(!write_report(sink,'['))return false;
    bool first=true;
    for(const auto& r:records) {
        if(!first&&!write_report(sink,','))return false;
        first=false;
        if(!write_report(sink,"{\"name\":")||!quoted(sink,r.name)||
           !write_report(sink,",\"symbol\":")||!quoted(sink,r.symbol)||
           !write_report(sink,",\"returnType\":")||!quoted_type(sink,r.result)||
           !write_report(sink,",\"parameterTypes\":["))return false;
        for(size_t i=0;i<r.parameters.size();++i) {
            if((i&&!write_report(sink,','))||!quoted_type(sink,r.parameters[i]))return false;
        }
        if(!write_report(sink,"],\"file\":")||!quoted(sink,r.file)||
           !write_report(sink,",\"line\":",r.line,",\"column\":",r.column,
             ",\"linkage\":\"C\",\"attachment\":\"global-module\",\"noexcept\":",r.is_noexcept?"true":"false",'}'))return false;
    }
    return write_report(sink,']');
}
template<class Sink>
bool write_native_module_bmi_json(Sink& sink,const NativeModuleBmi& b,const NativeModuleBmiWork& work,
                                  const std::string& source={},const std::string& object={},
                                  const std::string& bmi={},uint64_t object_bytes=0,uint64_t written_records=0) {
    using namespace native_module_json_detail;
    const bool provider=!source.empty();
    if(!write_report(sink,"{\"schema\":\"",provider?"cxc.native-module-provider.v1":"cxc.native-module-bmi.v1",
         "\",\"scope\":\"native-module-provider-v1\",\"accepted\":true,\"validatedBmi\":true,\"module\":")||
       !quoted(sink,b.module)||
       !write_report(sink,",\"target\":\"linux-x64\",\"cxxEdition\":",b.edition,",\"typedDeclarations\":",b.typed_declarations,
          ",\"privateFunctions\":",b.private_functions,",\"exportedFunctions\":",b.exports.size(),
          ",\"bmiBytes\":",work.bytes,",\"bmiReadRecords\":",work.records))return false;
    if(provider) {
        if(!write_report(sink,",\"source\":")||!quoted(sink,source)||
           !write_report(sink,",\"object\":")||!quoted(sink,object)||!write_report(sink,",\"bmi\":")||!quoted(sink,bmi)||
           !write_report(sink,",\"objectBytes\":",object_bytes,",\"bmiWriteRecords\":",written_records,",\"validatedObject\":true"))return false;
    }
    return write_report(sink,",\"exportRecords\":")&&write_native_module_exports_json(sink,b.exports)&&write_report(sink,"}\n");
}
}

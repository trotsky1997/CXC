// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

namespace driver {
inline constexpr uint32_t kNativeModuleBmiRecordLimit=4096;
inline constexpr uint32_t kNativeModuleBmiByteLimit=4*1024*1024;
struct NativeModuleBmiRecord {
    std::string name,symbol,file;
    uint32_t line=0,column=0;
    uint8_t result=0;
    std::vector<uint8_t> parameters;
    bool is_noexcept=false;
    bool operator==(const NativeModuleBmiRecord&) const = default;
};
struct NativeModuleBmi {
    std::string module;
    uint32_t edition=0,typed_declarations=0,private_functions=0;
    std::vector<NativeModuleBmiRecord> exports;
    bool operator==(const NativeModuleBmi&) const = default;
};
struct NativeModuleBmiWork { uint64_t bytes=0,records=0; };
bool native_module_name(const std::string&);
bool encode_native_module_bmi(const NativeModuleBmi&,std::vector<uint8_t>&,NativeModuleBmiWork&,std::string&);
bool decode_native_module_bmi(const std::vector<uint8_t>&,NativeModuleBmi&,NativeModuleBmiWork&,std::string&);
bool read_native_module_bmi(const std::string&,NativeModuleBmi&,NativeModuleBmiWork&,std::string&,
                            uint64_t max_bytes=kNativeModuleBmiByteLimit);
void write_native_module_exports_json(std::ostream&,const std::vector<NativeModuleBmiRecord>&);
void write_native_module_bmi_json(std::ostream&,const NativeModuleBmi&,const NativeModuleBmiWork&,
                                  const std::string& source={},const std::string& object={},
                                  const std::string& bmi={},uint64_t object_bytes=0,uint64_t written_records=0);
}

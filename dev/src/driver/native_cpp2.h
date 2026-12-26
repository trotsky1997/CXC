// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_cpp2_source_map.h"
#include "preprocess/source/source_files.h"
#include <cstdint>
#include <iosfwd>
#include <string>
#include <string_view>

namespace driver {
struct NativeCpp2Translation {
    static constexpr size_t max_source_bytes=256*1024;
    static constexpr size_t max_tokens=32768;
    static constexpr size_t max_functions=256;
    static constexpr size_t max_depth=64;
    std::string generated;
    NativeCpp2SourceMap map;
    uint64_t tokens=0,functions=0,parameters=0,statements=0,exact_tokens=0,synthetic_tokens=0;
    uint32_t error_offset=0;
    std::string error;
    bool write(std::ostream&,std::string_view source,std::string_view object,uint64_t object_bytes,uint32_t edition,bool strict) const;
};
bool translate_native_cpp2(std::string_view source,NativeCpp2Translation&);
bool read_native_cpp2_source(const std::string& path,std::string&,FileIdentity&,std::string& error);
}

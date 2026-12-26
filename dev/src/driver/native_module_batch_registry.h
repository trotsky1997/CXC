// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_module_bmi.h"
#include <cstddef>
#include <map>
#include <set>
#include <string>

namespace driver {
inline constexpr std::size_t kNativeModuleBatchProviderLimit=32;
inline constexpr uint64_t kNativeModuleBatchBytes=8*1024*1024;

struct NativeModuleBatchEntry {
    NativeModuleBmi bmi;
    NativeModuleBmiWork work;
    std::string path;
};
// Only the batch driver supplies actual provider BMI readbacks, already
// decoded by the physical Linux/x64 BMI reader. Retained record addresses
// stay stable across insertion of later providers and all importer units.
// No lookup opens the path or accepts an independently supplied BMI.
class NativeModuleBatchRegistry {
public:
    NativeModuleBatchRegistry()=default;
    NativeModuleBatchRegistry(const NativeModuleBatchRegistry&)=delete;
    NativeModuleBatchRegistry& operator=(const NativeModuleBatchRegistry&)=delete;
    bool add(const std::string& name,const std::string& path,NativeModuleBmi&& decoded,
             NativeModuleBmiWork read,std::string& error);
    const NativeModuleBatchEntry* find(const std::string& name,const std::string& path,
                                      uint32_t edition,std::string& error) const;
    uint64_t reads()const noexcept { return modules_.size(); }
    uint64_t bytes()const noexcept { return bytes_; }
    uint64_t records()const noexcept { return records_; }
private:
    std::map<std::string,NativeModuleBatchEntry> modules_;
    std::set<std::string> paths_,symbols_;
    uint64_t bytes_=0,records_=0;
    uint32_t edition_=0;
};
}

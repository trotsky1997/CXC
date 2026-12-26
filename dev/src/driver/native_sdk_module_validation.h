// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_module_bmi.h"

namespace driver {
inline constexpr uint64_t kNativeSdkModuleFileLimit=1024*1024;
// Both images must be the actual pinned selected SDK components. This
// validates their current typed ABI and physical callable definitions,
// not arbitrary machine-code semantics, authentication, or importer body safety.
bool validate_native_sdk_module(const std::vector<uint8_t>& bmi_image,
    const std::vector<uint8_t>& object_image,std::vector<NativeModuleBmiRecord>& exports,
    uint64_t& records,std::string& error,bool core=false);
}

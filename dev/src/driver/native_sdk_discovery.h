// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "driver/native_module_bmi.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace driver {
inline constexpr const char* kNativeSdkHeaderNames[] = {
    "limits.h", "stdint.h", "stddef.h", "string.h", "climits", "cstdint", "cstddef", "cstring"
};
inline constexpr std::size_t kNativeSdkHeaderCount = sizeof(kNativeSdkHeaderNames)/sizeof(kNativeSdkHeaderNames[0]);


// Native minimal SDK discovery is deliberately not installation, package
// integrity, header/runtime validation, or a general toolchain locator.
struct NativeSdkHeaderInput
{
    std::string path, text;
    uint64_t device = 0, inode = 0;
};

struct NativeSdkDiscovery
{
    std::string root, manifest, driver, sysroot, include_dir, runtime_archive, error;
    std::string profile, module_bmi, module_object;
    // Real OS observations; no hashing, full executable read or fallback.
    uint64_t manifest_bytes = 0, path_probes = 0, driver_bytes = 0;
    uint64_t header_files = 0, header_bytes = 0, archive_bytes = 0, archive_members = 0;
    uint64_t module_bmi_bytes=0,module_object_bytes=0,module_records=0;
    std::vector<NativeSdkHeaderInput> header_inputs;
    std::vector<uint8_t> archive_image;
    std::vector<NativeModuleBmiRecord> module_exports;
    bool headers_dir = false, libraries_dir = false;
    bool modules_installed=false,modules_selected=false;
    bool accepted() const { return error.empty() && !root.empty() && !manifest.empty() && !driver.empty() &&
        !sysroot.empty() && !include_dir.empty() && !runtime_archive.empty() && headers_dir && libraries_dir &&
        header_files==kNativeSdkHeaderCount && archive_members>0 &&
        (profile=="native-minimal" || profile=="native-modular") &&
        modules_installed==(profile=="native-modular") &&
        (modules_selected ? (modules_installed && !module_bmi.empty() && !module_object.empty() &&
            module_bmi_bytes && module_object_bytes && module_records==2 && module_exports.size()==2) :
            (module_bmi.empty() && module_object.empty() && !module_bmi_bytes && !module_object_bytes &&
             !module_records && module_exports.empty())); }
};

NativeSdkDiscovery discover_native_sdk(const std::string& root,
    const std::string& expected_version, bool consume = false,bool select_modules=false);

} // namespace driver

// SPDX-License-Identifier: Apache-2.0
#pragma once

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
    // Real OS observations; no hashing, full executable read or fallback.
    uint64_t manifest_bytes = 0, path_probes = 0, driver_bytes = 0;
    uint64_t header_files = 0, header_bytes = 0, archive_bytes = 0, archive_members = 0;
    std::vector<NativeSdkHeaderInput> header_inputs;
    std::vector<uint8_t> archive_image;
    bool headers_dir = false, libraries_dir = false;
    bool accepted() const { return error.empty() && !root.empty() && !manifest.empty() && !driver.empty() &&
        !sysroot.empty() && !include_dir.empty() && !runtime_archive.empty() && headers_dir && libraries_dir &&
        header_files==kNativeSdkHeaderCount && archive_members>0; }
};

NativeSdkDiscovery discover_native_sdk(const std::string& root,
    const std::string& expected_version, bool consume = false);

} // namespace driver

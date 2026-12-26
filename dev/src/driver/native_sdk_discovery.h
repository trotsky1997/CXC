// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <string>

namespace driver {

// Native minimal SDK discovery is deliberately not installation, package
// integrity, header/runtime validation, or a general toolchain locator.
struct NativeSdkDiscovery
{
    std::string root, manifest, driver, sysroot, error;
    // Real OS observations; no hashing, full executable read or fallback.
    uint64_t manifest_bytes = 0, path_probes = 0, driver_bytes = 0;
    bool headers_dir = false, libraries_dir = false;
    bool accepted() const { return error.empty() && !root.empty() && !manifest.empty() && !driver.empty() && !sysroot.empty(); }
};

NativeSdkDiscovery discover_native_sdk(const std::string& root,
    const std::string& expected_version);

} // namespace driver

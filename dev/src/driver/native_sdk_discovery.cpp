// SPDX-License-Identifier: Apache-2.0
#include "driver/native_sdk_discovery.h"
#include "driver/native_sdk_manifest_budget.h"
#include "driver/native_sdk_archive_validation.h"
#include "driver/native_sdk_module_validation.h"

#include <array>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>
#if defined(__linux__) && defined(__x86_64__)
#include <cx/native_pinned_regular_read_linux.hpp>
#endif

namespace driver {
namespace {
#if defined(__linux__) && defined(__x86_64__)
constexpr uint64_t kHeaderLimit = 64 * 1024;
constexpr uint64_t kArchiveLimit = 1 * 1024 * 1024;
constexpr std::string_view kIncludePrefix = "sysroot/usr/include/";
constexpr std::string_view kArchivePath = "sysroot/usr/lib/libcxrt-minimal.a";
constexpr std::string_view kModuleBmiPath="sysroot/usr/lib/cxc/modules/cx.sdk.bmi";
constexpr std::string_view kModuleObjectPath="sysroot/usr/lib/cxc/modules/cx.sdk.obj";
constexpr std::string_view kCoreIncludePrefix="sysroot/usr/lib/cxc/core-headers/include/";
constexpr std::string_view kCoreModuleBmiPath="sysroot/usr/lib/cxc/modules/cx.core.bmi";
constexpr std::string_view kCoreModuleObjectPath="sysroot/usr/lib/cxc/modules/cx.core.obj";
constexpr std::string_view kSystemHeaderPath="sysroot/usr/lib/cxc/system/include/cxc/system.h";
constexpr std::string_view kSystemIncludePath="sysroot/usr/lib/cxc/system/include";
constexpr std::string_view kSystemArchivePath="sysroot/usr/lib/cxc/system/libcxrt-system.a";
constexpr std::string_view kNetworkHeaderPath="sysroot/usr/lib/cxc/network/include/cxc/network.h";
constexpr std::string_view kNetworkIncludePath="sysroot/usr/lib/cxc/network/include";
constexpr std::string_view kNetworkArchivePath="sysroot/usr/lib/cxc/network/libcxrt-loopback.a";
constexpr std::string_view kErrnoIncludePrefix="sysroot/usr/lib/cxc/freestanding-errno/include/";
constexpr std::string_view kErrnoArchivePath="sysroot/usr/lib/cxc/freestanding-errno/libcxrt-errno.a";
constexpr std::string_view kStdioIncludePrefix="sysroot/usr/lib/cxc/freestanding-stdio/include/";
constexpr std::string_view kStdioArchivePath="sysroot/usr/lib/cxc/freestanding-stdio/libcxrt-stdio.a";
constexpr std::string_view kFreestandingIncludePrefix="sysroot/usr/lib/cxc/freestanding-headers/include/";
constexpr std::string_view kCstdlibIncludePrefix="sysroot/usr/lib/cxc/freestanding-cstdlib/include/";
constexpr std::string_view kCstdlibArchivePath="sysroot/usr/lib/cxc/freestanding-cstdlib/libcxrt-cstdlib.a";
constexpr std::string_view kOutputIncludePrefix="sysroot/usr/lib/cxc/freestanding-output/include/";
constexpr std::string_view kOutputArchivePath="sysroot/usr/lib/cxc/freestanding-output/libcxrt-output.a";
constexpr std::string_view kStringIncludePrefix="sysroot/usr/lib/cxc/freestanding-string/include/";
constexpr std::string_view kFunctionalIncludePrefix="sysroot/usr/lib/cxc/freestanding-functional/include/";
constexpr std::string_view kFunctionalArchivePath="sysroot/usr/lib/cxc/freestanding-functional/libcxrt-functional.a";
constexpr std::string_view kVectorIncludePrefix="sysroot/usr/lib/cxc/freestanding-vector/include/";
constexpr std::string_view kPlatformIncludePrefix="sysroot/usr/lib/cxc/freestanding-platform/include/";
constexpr std::string_view kPlatformArchivePath="sysroot/usr/lib/cxc/freestanding-platform/libcxrt-platform.a";
constexpr std::string_view kProcessIncludePrefix="sysroot/usr/lib/cxc/freestanding-process/include/";
constexpr std::string_view kProcessArchivePath="sysroot/usr/lib/cxc/freestanding-process/libcxrt-process.a";
constexpr std::string_view kMemoryIncludePrefix="sysroot/usr/lib/cxc/freestanding-memory/include/";
constexpr std::string_view kMemoryArchivePath="sysroot/usr/lib/cxc/freestanding-memory/libcxrt-memory.a";
constexpr std::string_view kStdexceptIncludePrefix="sysroot/usr/lib/cxc/freestanding-stdexcept/include/";
constexpr std::string_view kStdexceptArchivePath="sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a";
constexpr std::string_view kWorkerIncludePrefix="sysroot/usr/lib/cxc/freestanding-worker/include/";
constexpr std::string_view kWorkerArchivePath="sysroot/usr/lib/cxc/freestanding-worker/libcxrt-worker.a";
constexpr std::string_view kSystemErrorIncludePrefix="sysroot/usr/lib/cxc/freestanding-system-error/include/";
constexpr std::string_view kSystemErrorArchivePath="sysroot/usr/lib/cxc/freestanding-system-error/libcxrt-system-error.a";
constexpr std::string_view kFsPathsIncludePrefix="sysroot/usr/lib/cxc/freestanding-fs-paths/include/";
constexpr std::string_view kFsPathsArchivePath="sysroot/usr/lib/cxc/freestanding-fs-paths/libcxrt-fs-paths.a";
constexpr size_t kPathLimit = 4096;
constexpr size_t kComponentLimit = 256;

// The supported schema contains only ASCII field names and fixed ASCII
// string values. JSON escapes are decoded before equality/duplicate tests.
// The selected Native owning and borrowed text interfaces are deliberately
// separate. Discovery borrows live parsed strings or materializes the exact
// same counted visible bytes when its result/path requires ownership.
std::string_view borrow_sdk_text(const std::string& text) noexcept {
    return std::string_view(text.data(),text.size());
}
std::string own_sdk_text(std::string_view text) {
    return text.empty()?std::string{}:std::string(text.data(),text.size());
}

class Manifest
{
public:
    explicit Manifest(std::string_view bytes) : bytes_(bytes) {}
    bool validate(const std::string& version,std::string& profile,std::string& error)
    {
        unsigned fields = 0;
        constexpr size_t core_files=kNativeSdkHeaderCount+2;
        constexpr size_t stdio_start=core_files+8+kNativeSdkCoreHeaderCount+kNativeSdkErrnoHeaderCount+1;
        constexpr size_t freestanding_start=stdio_start+kNativeSdkStdioHeaderCount+1;
        constexpr size_t cstdlib_start=freestanding_start+kNativeSdkFreestandingHeaderCount;
        constexpr size_t output_start=cstdlib_start+kNativeSdkCstdlibHeaderCount+1;
        constexpr size_t string_start=output_start+kNativeSdkOutputHeaderCount+1;
        constexpr size_t functional_start=string_start+kNativeSdkStringHeaderCount;
        constexpr size_t vector_start=functional_start+kNativeSdkFunctionalHeaderCount+1;
        constexpr size_t platform_start=vector_start+kNativeSdkVectorHeaderCount;
        constexpr size_t process_start=platform_start+kNativeSdkPlatformHeaderCount+1;
        constexpr size_t memory_start=process_start+kNativeSdkProcessHeaderCount+1;
        constexpr size_t stdexcept_start=memory_start+kNativeSdkMemoryHeaderCount+1;
        constexpr size_t worker_start=stdexcept_start+kNativeSdkStdexceptHeaderCount+1;
        constexpr size_t system_error_start=worker_start+kNativeSdkWorkerHeaderCount+1;
        constexpr size_t fs_paths_start=system_error_start+kNativeSdkSystemErrorHeaderCount+1;
        std::array<bool,fs_paths_start+kNativeSdkFsPathsHeaderCount+1> seen{};
        std::string selected_profile;
        if (!object([&](const std::string& key) {
            unsigned bit = 0;
            std::string_view expected;
            if (key == "schema") { bit=1; expected="cxc.sdk.v1"; }
            else if (key == "profile") bit=2;
            else if (key == "version") { bit=4; expected=borrow_sdk_text(version); }
            else if (key == "host") { bit=8; expected="linux"; }
            else if (key == "triple") { bit=16; expected="x86_64-pc-linux-gnu"; }
            else if (key == "frontend") { bit=32; expected="bin/cxc"; }
            else if (key == "sysroot") { bit=64; expected="sysroot"; }
            else if (key == "files") bit=128;
            else return problem("unexpected native SDK manifest field: " + key);
            if (fields & bit) return problem("duplicate native SDK manifest field: " + key);
            fields |= bit;
            if (bit==2) {
                return string(selected_profile) &&
                    ((selected_profile=="native-minimal"||selected_profile=="native-modular"||selected_profile=="native-core-headers"||selected_profile=="native-core-module"||selected_profile=="native-system"||selected_profile=="native-network"||selected_profile=="native-freestanding-errno"||selected_profile=="native-freestanding-stdio"||selected_profile=="native-freestanding-headers"||selected_profile=="native-freestanding-runtime")||
                     problem("native SDK manifest profile mismatch"));
            }
            if (bit == 128) {
                if (!object([&](const std::string& path) {
                    const auto path_view=borrow_sdk_text(path);
                    size_t component = seen.size();
                    std::string_view wanted_kind;
                    if(path=="bin/cxc") { component=0; wanted_kind="native-driver"; }
                    else if(path_view==kArchivePath) {component=core_files-1; wanted_kind="native-runtime-archive";}
                    else if(path_view==kModuleBmiPath) {component=core_files;wanted_kind="native-module-bmi";}
                    else if(path_view==kModuleObjectPath) {component=core_files+1;wanted_kind="native-module-object";}
                    else if(path_view==kNetworkHeaderPath) {component=core_files+6+kNativeSdkCoreHeaderCount;wanted_kind="native-network-header";}
                    else if(path_view==kProcessArchivePath) {component=process_start+kNativeSdkProcessHeaderCount;wanted_kind="native-process-archive";}
                    else if(path_view.starts_with(kProcessIncludePrefix)) {
                        auto name=path_view.substr(kProcessIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkProcessHeaderCount;++i)if(name==kNativeSdkProcessHeaderNames[i]){component=process_start+i;wanted_kind="native-process-header";break;}
                    }
                    else if(path_view==kMemoryArchivePath) {component=memory_start+kNativeSdkMemoryHeaderCount;wanted_kind="native-memory-archive";}
                    else if(path_view.starts_with(kMemoryIncludePrefix)) {
                        auto name=path_view.substr(kMemoryIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkMemoryHeaderCount;++i)if(name==kNativeSdkMemoryHeaderNames[i]){component=memory_start+i;wanted_kind="native-memory-header";break;}
                    }
                    else if(path_view==kStdexceptArchivePath) {component=stdexcept_start+kNativeSdkStdexceptHeaderCount;wanted_kind="native-stdexcept-archive";}
                    else if(path_view.starts_with(kStdexceptIncludePrefix)) {
                        auto name=path_view.substr(kStdexceptIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkStdexceptHeaderCount;++i)if(name==kNativeSdkStdexceptHeaderNames[i]){component=stdexcept_start+i;wanted_kind="native-stdexcept-header";break;}
                    }
                    else if(path_view==kWorkerArchivePath) {component=worker_start+kNativeSdkWorkerHeaderCount;wanted_kind="native-worker-archive";}
                    else if(path_view.starts_with(kWorkerIncludePrefix)) {
                        auto name=path_view.substr(kWorkerIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkWorkerHeaderCount;++i)if(name==kNativeSdkWorkerHeaderNames[i]){component=worker_start+i;wanted_kind="native-worker-header";break;}
                    }
                    else if(path_view==kSystemErrorArchivePath) {component=system_error_start+kNativeSdkSystemErrorHeaderCount;wanted_kind="native-system-error-archive";}
                    else if(path_view.starts_with(kSystemErrorIncludePrefix)) {
                        auto name=path_view.substr(kSystemErrorIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkSystemErrorHeaderCount;++i)if(name==kNativeSdkSystemErrorHeaderNames[i]){component=system_error_start+i;wanted_kind="native-system-error-header";break;}
                    }

                    else if(path_view==kFsPathsArchivePath) {component=fs_paths_start+kNativeSdkFsPathsHeaderCount;wanted_kind="native-fs-paths-archive";}
                    else if(path_view.starts_with(kFsPathsIncludePrefix)) {
                        auto name=path_view.substr(kFsPathsIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkFsPathsHeaderCount;++i)if(name==kNativeSdkFsPathsHeaderNames[i]){component=fs_paths_start+i;wanted_kind="native-fs-paths-header";break;}
                    }

                    else if(path_view==kPlatformArchivePath) {component=platform_start+kNativeSdkPlatformHeaderCount;wanted_kind="native-platform-archive";}
                    else if(path_view.starts_with(kPlatformIncludePrefix)) {
                        auto name=path_view.substr(kPlatformIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkPlatformHeaderCount;++i)if(name==kNativeSdkPlatformHeaderNames[i]){component=platform_start+i;wanted_kind="native-platform-header";break;}
                    }
                    else if(path_view==kFunctionalArchivePath) {component=functional_start+kNativeSdkFunctionalHeaderCount;wanted_kind="native-functional-archive";}
                    else if(path_view.starts_with(kFunctionalIncludePrefix)) {
                        auto name=path_view.substr(kFunctionalIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkFunctionalHeaderCount;++i)if(name==kNativeSdkFunctionalHeaderNames[i]){component=functional_start+i;wanted_kind="native-functional-header";break;}
                    }
                    else if(path_view.starts_with(kVectorIncludePrefix)) {
                        auto name=path_view.substr(kVectorIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkVectorHeaderCount;++i)if(name==kNativeSdkVectorHeaderNames[i]){component=vector_start+i;wanted_kind="native-vector-header";break;}
                    }
                    else if(path_view.starts_with(kStringIncludePrefix)) {
                        auto name=path_view.substr(kStringIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkStringHeaderCount;++i)if(name==kNativeSdkStringHeaderNames[i]){component=string_start+i;wanted_kind="native-string-header";break;}
                    }
                    else if(path_view==kOutputArchivePath) {component=output_start+kNativeSdkOutputHeaderCount;wanted_kind="native-output-archive";}
                    else if(path_view.starts_with(kOutputIncludePrefix)) {
                        auto name=path_view.substr(kOutputIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkOutputHeaderCount;++i)if(name==kNativeSdkOutputHeaderNames[i]){component=output_start+i;wanted_kind="native-output-header";break;}
                    }
                    else if(path_view==kCstdlibArchivePath) {component=cstdlib_start+kNativeSdkCstdlibHeaderCount;wanted_kind="native-cstdlib-archive";}
                    else if(path_view.starts_with(kCstdlibIncludePrefix)) {
                        auto name=path_view.substr(kCstdlibIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkCstdlibHeaderCount;++i)if(name==kNativeSdkCstdlibHeaderNames[i]){component=cstdlib_start+i;wanted_kind="native-cstdlib-header";break;}
                    }
                    else if(path_view==kStdioArchivePath) {component=stdio_start+kNativeSdkStdioHeaderCount;wanted_kind="native-stdio-archive";}
                    else if(path_view.starts_with(kStdioIncludePrefix)) {
                        auto name=path_view.substr(kStdioIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkStdioHeaderCount;++i)if(name==kNativeSdkStdioHeaderNames[i]){component=stdio_start+i;wanted_kind="native-stdio-header";break;}
                    }
                    else if(path_view.starts_with(kFreestandingIncludePrefix)) {
                        auto name=path_view.substr(kFreestandingIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkFreestandingHeaderCount;++i)if(name==kNativeSdkFreestandingHeaderNames[i]){component=freestanding_start+i;wanted_kind="native-freestanding-header";break;}
                    }
                    else if(path_view==kErrnoArchivePath) {component=core_files+8+kNativeSdkCoreHeaderCount+kNativeSdkErrnoHeaderCount;wanted_kind="native-errno-archive";}
                    else if(path_view.starts_with(kErrnoIncludePrefix)) {
                        auto name=path_view.substr(kErrnoIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkErrnoHeaderCount;++i)if(name==kNativeSdkErrnoHeaderNames[i]){component=core_files+8+kNativeSdkCoreHeaderCount+i;wanted_kind="native-errno-header";break;}
                    }
                    else if(path_view==kNetworkArchivePath) {component=core_files+7+kNativeSdkCoreHeaderCount;wanted_kind="native-network-archive";}
                    else if(path_view==kSystemHeaderPath) {component=core_files+4+kNativeSdkCoreHeaderCount;wanted_kind="native-system-header";}
                    else if(path_view==kSystemArchivePath) {component=core_files+5+kNativeSdkCoreHeaderCount;wanted_kind="native-system-archive";}
                    else if(path_view==kCoreModuleBmiPath) {component=core_files+2+kNativeSdkCoreHeaderCount;wanted_kind="native-module-bmi";}
                    else if(path_view==kCoreModuleObjectPath) {component=core_files+3+kNativeSdkCoreHeaderCount;wanted_kind="native-module-object";}
                    else if(path_view.starts_with(kCoreIncludePrefix)) {
                        const auto name=path_view.substr(kCoreIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkCoreHeaderCount;++i)
                            if(name==kNativeSdkCoreHeaderNames[i]) {component=core_files+2+i;wanted_kind="native-core-header";break;}
                    }
                    else if(path_view.starts_with(kIncludePrefix)) {
                        const auto name=path_view.substr(kIncludePrefix.size());
                        for(size_t i=0;i<kNativeSdkHeaderCount;++i)
                            if(name==kNativeSdkHeaderNames[i]) {component=i+1;wanted_kind="native-header";break;}
                    }
                    if(component==seen.size())return problem("unexpected native SDK component path: "+path);
                    if(seen[component])return problem("duplicate native SDK component path: "+path);
                    seen[component]=true;
                    bool kind = false;
                    if (!object([&](const std::string& field) {
                        if (kind || field != "kind")
                            return problem("native SDK component has unexpected or duplicate field: "+path);
                        kind = true;
                        std::string value;
                        return string(value) && (borrow_sdk_text(value)==wanted_kind ||
                            problem("native SDK component kind mismatch: "+path));
                    })) return false;
                    return kind || problem("native SDK component kind is missing: "+path);
                })) return false;
                return true;
            }
            std::string value;
            return string(value) && (borrow_sdk_text(value) == expected ||
                problem("native SDK manifest " + key + " mismatch"));
        })) {
            error=error_.empty() ? "native SDK manifest is not a valid minimal JSON object" : error_;
            return false;
        }
        whitespace();
        if (pos_ != bytes_.size() || fields != 255) {
            error = pos_ != bytes_.size() ? "native SDK manifest contains trailing content" :
                "native SDK manifest is missing a required field";
            return false;
        }
        for(size_t i=0;i<core_files;++i)
            if(!seen[i]) {
                error="native SDK files are missing required components";return false;
            }
        const bool modular=selected_profile=="native-modular";
        if(seen[core_files]!=modular || seen[core_files+1]!=modular) {
            error=modular?"native modular SDK files are missing required module components":
                "native minimal SDK manifest contains unexpected module components";
            return false;
        }
        const bool core_headers=selected_profile=="native-core-headers"||selected_profile=="native-core-module";
        const bool core_module=selected_profile=="native-core-module";
        for(size_t i=0;i<kNativeSdkCoreHeaderCount;++i)
            if(seen[core_files+2+i]!=core_headers) {error="native Core header manifest closure mismatch";return false;}
        if(seen[core_files+2+kNativeSdkCoreHeaderCount]!=core_module ||
           seen[core_files+3+kNativeSdkCoreHeaderCount]!=core_module) {
            error="native Core module manifest closure mismatch";return false;
        }
        const bool system=selected_profile=="native-system";
        if(seen[core_files+4+kNativeSdkCoreHeaderCount]!=system ||
           seen[core_files+5+kNativeSdkCoreHeaderCount]!=system) {
            error="native system manifest component closure mismatch";return false;
        }
        const bool network=selected_profile=="native-network";
        if(seen[core_files+6+kNativeSdkCoreHeaderCount]!=network ||
           seen[core_files+7+kNativeSdkCoreHeaderCount]!=network) {
            error="native network manifest component closure mismatch";return false;
        }
        const bool has_stdio=selected_profile=="native-freestanding-stdio"||selected_profile=="native-freestanding-runtime";
        const bool has_freestanding_headers=selected_profile=="native-freestanding-headers"||selected_profile=="native-freestanding-runtime";
        const bool has_errno=selected_profile=="native-freestanding-errno"||has_stdio;
        const bool has_cstdlib=selected_profile=="native-freestanding-runtime";
        for(size_t i=0;i<=kNativeSdkProcessHeaderCount;++i)if(seen[process_start+i]!=has_cstdlib){error="native freestanding process manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkMemoryHeaderCount;++i)if(seen[memory_start+i]!=has_cstdlib){error="native freestanding memory manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkStdexceptHeaderCount;++i)if(seen[stdexcept_start+i]!=has_cstdlib){error="native freestanding stdexcept manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkWorkerHeaderCount;++i)if(seen[worker_start+i]!=has_cstdlib){error="native freestanding worker manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkSystemErrorHeaderCount;++i)if(seen[system_error_start+i]!=has_cstdlib){error="native freestanding system_error manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkFsPathsHeaderCount;++i)if(seen[fs_paths_start+i]!=has_cstdlib){error="native freestanding fs_paths manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkPlatformHeaderCount;++i)if(seen[platform_start+i]!=has_cstdlib){error="native freestanding platform manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkFunctionalHeaderCount;++i)if(seen[functional_start+i]!=has_cstdlib){error="native freestanding functional manifest closure mismatch";return false;}
        for(size_t i=0;i<kNativeSdkVectorHeaderCount;++i)if(seen[vector_start+i]!=has_cstdlib){error="native freestanding vector manifest closure mismatch";return false;}
        for(size_t i=0;i<kNativeSdkStringHeaderCount;++i)if(seen[string_start+i]!=has_cstdlib){error="native freestanding string manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkOutputHeaderCount;++i)if(seen[output_start+i]!=has_cstdlib){error="native freestanding output manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkCstdlibHeaderCount;++i)if(seen[cstdlib_start+i]!=has_cstdlib){error="native freestanding cstdlib manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkStdioHeaderCount;++i)if(seen[stdio_start+i]!=has_stdio){error="native freestanding stdio manifest closure mismatch";return false;}
        for(size_t i=0;i<kNativeSdkFreestandingHeaderCount;++i)if(seen[freestanding_start+i]!=has_freestanding_headers){error="native freestanding header manifest closure mismatch";return false;}
        for(size_t i=0;i<=kNativeSdkErrnoHeaderCount;++i)if(seen[core_files+8+kNativeSdkCoreHeaderCount+i]!=has_errno){error="native freestanding errno manifest closure mismatch";return false;}
        profile=std::move(selected_profile);
        return true;
    }

private:
    std::string_view bytes_;
    size_t pos_ = 0;
    std::string error_;

    bool problem(std::string message)
    {
        if (error_.empty()) error_=std::move(message);
        return false;
    }
    void whitespace()
    {
        while (pos_ < bytes_.size() &&
            (bytes_[pos_]==' ' || bytes_[pos_]=='\t' || bytes_[pos_]=='\r' || bytes_[pos_]=='\n')) ++pos_;
    }
    bool take(char c)
    {
        whitespace();
        if (pos_ == bytes_.size() || bytes_[pos_] != c) return false;
        ++pos_;
        return true;
    }
    static int hex(unsigned char c)
    {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }
    bool string(std::string& out)
    {
        if (!take('"')) return false;
        out.clear();
        while (pos_ < bytes_.size()) {
            unsigned char c = static_cast<unsigned char>(bytes_[pos_++]);
            if (c == '"') return true;
            if (c < 0x20 || c >= 0x7f) return problem("native SDK manifest strings must use the minimal ASCII schema");
            if (c == '\\') {
                if (pos_ == bytes_.size()) return false;
                c = static_cast<unsigned char>(bytes_[pos_++]);
                switch(c) {
                case '"': case '\\': case '/': break;
                case 'u': {
                    unsigned code=0;
                    for (int i=0;i<4;++i) {
                        if (pos_==bytes_.size()) return false;
                        const auto digit=hex(static_cast<unsigned char>(bytes_[pos_++]));
                        if (digit < 0) return false;
                        code=(code<<4)|static_cast<unsigned>(digit);
                    }
                    if (code<0x20 || code>=0x7f)
                        return problem("native SDK manifest strings must use the minimal ASCII schema");
                    c=static_cast<unsigned char>(code);
                    break;
                }
                // Control characters cannot belong to any supported field,
                // value, or component coordinate in the minimal profile.
                default: return false;
                }
            }
            if (out.size() == kPathLimit) return problem("native SDK manifest string exceeds its bound");
            out.push_back(static_cast<char>(c));
        }
        return false;
    }
    template<class Consume>
    bool object(Consume consume)
    {
        if (!take('{')) return false;
        if (take('}')) return true;
        for (;;) {
            std::string key;
            if (!string(key) || !take(':') || !consume(key)) return false;
            if (take('}')) return true;
            if (!take(',')) return false;
        }
    }
};

// Actual bounded Native pinned file/dir ownership. The same provider is
// linked into the maintenance compiler and the selected Native SDK.
using cx::native::PinnedReadDirectory;
using cx::native::PinnedRegularRead;
using cx::native::PinnedReadMetadata;
using cx::native::PinnedReadWork;

bool valid_utf8(std::string_view value)
{
    size_t i=0;
    while(i<value.size()) {
        unsigned lead=static_cast<unsigned char>(value[i++]);
        if(lead<0x20 || lead==0x7f) return false;
        if(lead<0x80) continue;
        unsigned count=0, code=0, minimum=0;
        if(lead>=0xc2 && lead<=0xdf) {count=1;code=lead&0x1f;minimum=0x80;}
        else if(lead>=0xe0 && lead<=0xef) {count=2;code=lead&0xf;minimum=0x800;}
        else if(lead>=0xf0 && lead<=0xf4) {count=3;code=lead&7;minimum=0x10000;}
        else return false;
        if(count>value.size()-i) return false;
        while(count--) {
            unsigned next=static_cast<unsigned char>(value[i++]);
            if((next&0xc0)!=0x80) return false;
            code=(code<<6)|(next&0x3f);
        }
        if(code<minimum || code>0x10ffff || (code>=0xd800 && code<=0xdfff)) return false;
    }
    return true;
}
bool root_components(const std::string& root,std::vector<std::string>& pieces)
{
    if(root.size()<2 || root.size()>kPathLimit || root.front()!='/' ||
       root.back()=='/' || !valid_utf8(borrow_sdk_text(root))) return false;
    size_t start=1;
    for (;;) {
        const auto end=root.find('/',start);
        auto part=root.substr(start,end==std::string::npos ? end : end-start);
        if(part.empty() || part=="." || part==".." || pieces.size()==kComponentLimit)
            return false;
        pieces.push_back(std::move(part));
        if(end==std::string::npos)break;
        start=end+1;
    }
    return !pieces.empty();
}
// Keep the existing logical path-attempt counters (one per directory,
// pin, reopen, or current-image probe), including refused component
// attempts. The provider itself checks the actual Linux operations.
PinnedReadDirectory directory(const PinnedReadDirectory& parent,const std::string& name,NativeSdkDiscovery& result)
{
    ++result.path_probes;
    PinnedReadWork work{};PinnedReadDirectory child;
    (void)child.child(parent,name.c_str(),name.size(),work);
    return child;
}
PinnedRegularRead pin_regular(const PinnedReadDirectory& parent,const std::string& name,
    PinnedReadMetadata& entry,NativeSdkDiscovery& result)
{
    ++result.path_probes;
    PinnedReadWork work{};PinnedRegularRead file;
    if(file.pin(parent,name.c_str(),name.size(),work)==0)entry=file.metadata();
    return file;
}
int open_verified(PinnedRegularRead& file,PinnedReadMetadata& entry,NativeSdkDiscovery& result,size_t limit)
{
    ++result.path_probes;
    PinnedReadWork work{};
    const int rc=file.open(limit,work);
    if(rc==0)entry=file.metadata();
    return rc;
}
PinnedRegularRead ordinary(const PinnedReadDirectory& parent,const std::string& name,
    PinnedReadMetadata& entry,NativeSdkDiscovery& result,size_t limit)
{
    auto file=pin_regular(parent,name,entry,result);
    if(file.pinned())(void)open_verified(file,entry,result,limit);
    return file;
}
bool read_exact(PinnedRegularRead& file,void* out,size_t size,uint64_t& count)
{
    PinnedReadWork work{};
    const int rc=file.read_exact(out,size,work);
    count+=work.bytes;
    return rc==0;
}
bool at_eof(PinnedRegularRead& file,uint64_t& count)
{
    PinnedReadWork work{};
    const int rc=file.finish(work);
    count+=work.bytes;
    return rc==0;
}
bool elf64_driver(const std::array<unsigned char,64>& header)
{
    const auto le16=[&](size_t pos){return unsigned(header[pos])|(unsigned(header[pos+1])<<8);};
    return header[0]==0x7f && header[1]=='E' && header[2]=='L' && header[3]=='F' &&
        header[4]==2 && header[5]==1 && header[6]==1 &&
        (le16(16)==2 || le16(16)==3) && le16(18)==62 &&
        header[20]==1 && header[21]==0 && header[22]==0 && header[23]==0 &&
        le16(52)==64;
}
#endif
} // namespace

NativeSdkDiscovery discover_native_sdk(const std::string& root,
    const std::string& expected_version,bool consume,bool select_modules,bool select_core_headers,bool select_core_module,bool select_system,bool select_network,bool select_errno,bool select_stdio,bool select_freestanding_headers)
{
    NativeSdkDiscovery result;
    const auto reject=[&](std::string message) {
        result.error=std::move(message);
        // Partial attempts expose only observed work, never accepted paths.
        result.root.clear();result.manifest.clear();result.driver.clear();result.sysroot.clear();
        result.include_dir.clear();result.runtime_archive.clear();
        result.headers_dir=false;result.libraries_dir=false;
        result.header_inputs.clear();result.archive_image.clear();result.system_archive_image.clear();
        result.system_header.clear();result.system_include_dir.clear();result.system_archive.clear();
        result.system_installed=false;result.system_selected=false;
        result.network_installed=false;result.network_selected=false;
        result.network_header.clear();result.network_include_dir.clear();result.network_archive.clear();result.network_archive_image.clear();
        result.errno_installed=false;result.errno_selected=false;result.errno_include_dir.clear();result.errno_archive.clear();result.errno_archive_image.clear();
        result.stdio_installed=false;result.stdio_selected=false;result.stdio_include_dir.clear();result.stdio_archive.clear();result.stdio_archive_image.clear();
        result.freestanding_headers_installed=false;result.freestanding_headers_selected=false;result.freestanding_include_dir.clear();
        result.cstdlib_installed=false;result.cstdlib_selected=false;result.cstdlib_include_dir.clear();result.cstdlib_archive.clear();result.cstdlib_archive_image.clear();
        result.functional_installed=false;result.functional_selected=false;result.functional_include_dir.clear();result.functional_archive.clear();result.functional_archive_image.clear();
        result.process_installed=false;result.process_selected=false;result.process_include_dir.clear();result.process_archive.clear();result.process_archive_image.clear();
        result.memory_installed=false;result.memory_selected=false;result.memory_include_dir.clear();result.memory_archive.clear();result.memory_archive_image.clear();
        result.stdexcept_installed=false;result.stdexcept_selected=false;result.stdexcept_include_dir.clear();result.stdexcept_archive.clear();result.stdexcept_archive_image.clear();
        result.worker_installed=false;result.worker_selected=false;result.worker_include_dir.clear();result.worker_archive.clear();result.worker_archive_image.clear();
        result.system_error_installed=false;result.system_error_selected=false;result.system_error_include_dir.clear();result.system_error_archive.clear();result.system_error_archive_image.clear();
        result.fs_paths_installed=false;result.fs_paths_selected=false;result.fs_paths_include_dir.clear();result.fs_paths_archive.clear();result.fs_paths_archive_image.clear();
        result.platform_installed=false;result.platform_selected=false;result.platform_include_dir.clear();result.platform_archive.clear();result.platform_archive_image.clear();
        result.vector_installed=false;result.vector_selected=false;result.vector_include_dir.clear();
        result.string_installed=false;result.string_selected=false;result.string_include_dir.clear();
        result.output_installed=false;result.output_selected=false;result.output_include_dir.clear();result.output_archive.clear();result.output_archive_image.clear();
        result.profile.clear();result.module_bmi.clear();result.module_object.clear();result.module_exports.clear();
        result.modules_installed=false;result.modules_selected=false;
        result.core_headers_installed=false;result.core_headers_selected=false;result.core_module_installed=false;result.core_module_selected=false;
        result.core_include_dir.clear();result.core_module_bmi.clear();result.core_module_object.clear();result.core_module_exports.clear();
        return std::move(result);
    };
#if defined(__linux__) && defined(__x86_64__)
    std::vector<std::string> pieces;
    if(!root_components(root,pieces))
        return reject("native SDK root must be an explicit absolute normalized path");
    ++result.path_probes;
    PinnedReadDirectory prefix;PinnedReadWork root_work{};
    if(prefix.root(root_work)!=0)return reject("native SDK root is unavailable");
    for(const auto& component:pieces) {
        auto next=directory(prefix,component,result);
        if(!next.valid())return reject("native SDK root contains an unavailable, linked or non-directory component: "+component);
        prefix=std::move(next);
    }
    auto share=directory(prefix,"share",result);
    if(!share.valid())return reject("native SDK manifest directory share is unavailable or linked");
    auto config=directory(share,"cxc",result);
    if(!config.valid())return reject("native SDK manifest directory share/cxc is unavailable or linked");
    PinnedReadMetadata metadata{};
    auto manifest=pin_regular(config,"sdk.json",metadata,result);
    if(!manifest.pinned())return reject("native SDK manifest share/cxc/sdk.json is missing, linked or not a regular file");
    const int manifest_open=open_verified(manifest,metadata,result,kNativeSdkManifestLimit);
    if(manifest_open==-27)return reject("native SDK manifest exceeds its bounded size");
    if(manifest_open!=0)return reject("native SDK manifest share/cxc/sdk.json is missing, linked or not a regular file");
    std::string bytes(static_cast<size_t>(metadata.size),'\0');
    if(!read_exact(manifest,bytes.data(),bytes.size(),result.manifest_bytes) ||
       !at_eof(manifest,result.manifest_bytes))
        return reject("cannot read complete bounded native SDK manifest");
    std::string parse_error;
    if(expected_version.empty() || !Manifest(borrow_sdk_text(bytes)).validate(expected_version,result.profile,parse_error))
        return reject(parse_error.empty() ? "current native SDK version is unavailable" : std::move(parse_error));
    result.modules_installed=result.profile=="native-modular";
    if(select_modules && !result.modules_installed)
        return reject("native SDK module components are not installed in the selected profile");
    result.core_headers_installed=result.profile=="native-core-headers"||result.profile=="native-core-module";
    result.core_module_installed=result.profile=="native-core-module";
    if(select_core_module)select_core_headers=true;
    if((select_modules && select_core_headers) || (select_core_headers && !result.core_headers_installed) ||
       (select_core_module && !result.core_module_installed))
        return reject("native Core package components are not installed in the selected profile");
    result.system_installed=result.profile=="native-system";
    if(select_system && (!result.system_installed || select_modules || select_core_headers))
        return reject("native system components are not installed in the selected profile");
    result.network_installed=result.profile=="native-network";
    if(select_network && (!result.network_installed || select_modules || select_core_headers || select_system))
        return reject("native network components are not installed in the selected profile");
    result.stdio_installed=result.profile=="native-freestanding-stdio"||result.profile=="native-freestanding-runtime";
    result.freestanding_headers_installed=result.profile=="native-freestanding-headers"||result.profile=="native-freestanding-runtime";
    result.cstdlib_installed=result.profile=="native-freestanding-runtime";
    result.output_installed=result.cstdlib_installed;
    result.string_installed=result.cstdlib_installed;
    result.functional_installed=result.cstdlib_installed;
    result.vector_installed=result.cstdlib_installed;
    result.platform_installed=result.cstdlib_installed;
    result.process_installed=result.cstdlib_installed;
    result.memory_installed=result.cstdlib_installed;
    result.stdexcept_installed=result.cstdlib_installed;
    result.worker_installed=result.cstdlib_installed;
    result.system_error_installed=result.cstdlib_installed;
    result.fs_paths_installed=result.cstdlib_installed;
    const bool select_cstdlib=select_stdio&&select_freestanding_headers;
    if(select_cstdlib&&!result.cstdlib_installed)
        return reject("native freestanding cstdlib is not installed in the combined runtime profile");
    if(select_stdio)select_errno=true;
    if(select_stdio&&(!result.stdio_installed||select_modules||select_core_headers||select_system||select_network))
        return reject("native freestanding stdio component is not installed in the selected profile");
    if(select_freestanding_headers&&(!result.freestanding_headers_installed||select_modules||select_core_headers||select_system||select_network))
        return reject("native freestanding headers are not installed in the selected profile");
    result.errno_installed=result.profile=="native-freestanding-errno"||result.stdio_installed;
    if(select_errno && (!result.errno_installed||select_modules||select_core_headers||select_system||select_network))
        return reject("native freestanding errno component is not installed in the selected profile");
    auto bin=directory(prefix,"bin",result);
    if(!bin.valid())return reject("native SDK bin directory is unavailable or linked");
    PinnedReadMetadata driver_entry{};
    auto executable=ordinary(bin,"cxc",driver_entry,result,static_cast<size_t>(-1));
    if(!executable.readable() || !driver_entry.executable)
        return reject("native SDK bin/cxc is missing, linked or not a regular executable");
    std::array<unsigned char,64> header{};
    if(!read_exact(executable,reinterpret_cast<char*>(header.data()),header.size(),result.driver_bytes) ||
       !elf64_driver(header))
        return reject("native SDK bin/cxc is not a Linux x86-64 ELF64 executable");
    // argv[0] may be an alias. The kernel's current image identity is the
    // witness; never execute a manifest-specified or PATH-found program.
    ++result.path_probes;
    PinnedReadWork image_work{};
    if(cx::native::pinned_read_current_image(driver_entry,image_work)!=0)
        return reject("native SDK bin/cxc is not the running CXC executable");
    auto sysroot=directory(prefix,"sysroot",result);
    if(!sysroot.valid())return reject("native SDK sysroot is missing, linked or not a directory");
    auto usr=directory(sysroot,"usr",result);
    if(!usr.valid())return reject("native SDK sysroot/usr is missing, linked or not a directory");
    auto include=directory(usr,"include",result);
    if(!include.valid())return reject("native SDK include directory is missing, linked or not a directory");
    // All exact named header files have to be physically present and
    // ordinary, bounded, nonempty regular files. Content is consumed by
    // the actual Native compilation, not a hash or text scan at inspect.
    for(const char* name:kNativeSdkHeaderNames) {
        PinnedReadMetadata status{};
        auto header=pin_regular(include,name,status,result);
        if(!header.pinned() || status.size<=0 || static_cast<uint64_t>(status.size)>kHeaderLimit)
            return reject(std::string("native SDK header is missing, linked or not a bounded regular file: ")+name);
        if(consume) {
            const bool opened=open_verified(header,status,result,kHeaderLimit)==0;
            if(!opened || status.size<=0 || static_cast<uint64_t>(status.size)>kHeaderLimit)
                return reject(std::string("cannot read pinned bounded native SDK header: ")+name);
            std::string text(static_cast<size_t>(status.size),'\0');
            if(!read_exact(header,text.data(),text.size(),result.header_bytes) ||
               !at_eof(header,result.header_bytes))
                return reject(std::string("cannot read complete native SDK header: ")+name);
            result.header_inputs.push_back({root+"/"+own_sdk_text(kIncludePrefix)+name,
                std::move(text),static_cast<uint64_t>(status.device),static_cast<uint64_t>(status.inode)});
        }
        ++result.header_files;
    }
    auto lib=directory(usr,"lib",result);
    if(!lib.valid())return reject("native SDK library directory is missing, linked or not a directory");
    PinnedReadMetadata archive_entry{};
    auto archive=ordinary(lib,"libcxrt-minimal.a",archive_entry,result,kArchiveLimit);
    if(!archive.readable() || archive_entry.size<=0 || static_cast<uint64_t>(archive_entry.size)>kArchiveLimit)
        return reject("native SDK runtime archive is missing, linked or not a bounded regular file");
    std::vector<uint8_t> archive_contents(static_cast<size_t>(archive_entry.size));
    if(!read_exact(archive,reinterpret_cast<char*>(archive_contents.data()),archive_contents.size(),result.archive_bytes) ||
       !at_eof(archive,result.archive_bytes))
        return reject("cannot read complete bounded native SDK runtime archive");
    std::string archive_error;
    if(!validate_native_sdk_archive(archive_contents,result.archive_members,archive_error))
        return reject("native SDK runtime archive: "+archive_error);
    if(consume)result.archive_image=std::move(archive_contents);
    // The optional public header closure is in a distinct include root,
    // never in the implicit minimal SDK include search.
    if(select_core_headers) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native Core header directory is unavailable or linked");
        auto component=directory(cxc,"core-headers",result);
        if(!component.valid())return reject("native Core header component is unavailable or linked");
        auto public_include=directory(component,"include",result);
        if(!public_include.valid())return reject("native Core include directory is unavailable or linked");
        auto cx=directory(public_include,"cx",result);
        if(!cx.valid())return reject("native Core public namespace directory is unavailable or linked");
        auto core=directory(cx,"core",result);
        if(!core.valid())return reject("native Core header namespace is unavailable or linked");
        for(const char* path:kNativeSdkCoreHeaderNames) {
            std::string_view relative(path);
            const bool umbrella=relative=="cx/core.hpp";
            const auto leaf=own_sdk_text(relative.substr(umbrella?3:8));
            const auto& parent=umbrella?cx:core;
            PinnedReadMetadata status{};
            auto header=pin_regular(parent,leaf,status,result);
            if(!header.pinned() || status.size<=0 || static_cast<uint64_t>(status.size)>kHeaderLimit)
                return reject("native Core header is missing, linked or not bounded: "+std::string(path));
            if(consume) {
                const bool opened=open_verified(header,status,result,kHeaderLimit)==0;
                if(!opened || status.size<=0 || static_cast<uint64_t>(status.size)>kHeaderLimit)
                    return reject("cannot read pinned bounded native Core header: "+std::string(path));
                std::string text(static_cast<size_t>(status.size),'\0');
                if(!read_exact(header,text.data(),text.size(),result.core_header_bytes) ||
                   !at_eof(header,result.core_header_bytes))
                    return reject("cannot read complete native Core header: "+std::string(path));
                result.header_inputs.push_back({root+"/"+own_sdk_text(kCoreIncludePrefix)+path,
                    std::move(text),static_cast<uint64_t>(status.device),static_cast<uint64_t>(status.inode)});
            }
            ++result.core_header_files;
            result.core_header_extent_bytes+=static_cast<uint64_t>(status.size);
        }
        result.core_headers_selected=true;
        result.core_include_dir=root+"/"+own_sdk_text(kCoreIncludePrefix.substr(0,kCoreIncludePrefix.size()-1));
    }
    // Core-only inspection/consumption deliberately does not even probe
    // optional module directories or files. A declared installed profile
    // is not evidence of actual selected optional material.
    if(select_modules || select_core_module) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native SDK module directory lib/cxc is unavailable or linked");
        auto modules=directory(cxc,"modules",result);
        if(!modules.valid())return reject("native SDK module directory is unavailable or linked");
        std::vector<uint8_t> bmi_image,object_image;
        auto read_module=[&](const char* name,std::vector<uint8_t>& image,uint64_t& count) {
            PinnedReadMetadata status{};
            auto file=ordinary(modules,name,status,result,kNativeSdkModuleFileLimit);
            if(!file.readable() || status.size<=0 || static_cast<uint64_t>(status.size)>kNativeSdkModuleFileLimit)
                return false;
            image.resize(static_cast<size_t>(status.size));
            return read_exact(file,reinterpret_cast<char*>(image.data()),image.size(),count)&&
                at_eof(file,count);
        };
        const bool core=select_core_module;
        auto& bmi_bytes=core?result.core_module_bmi_bytes:result.module_bmi_bytes;
        auto& object_bytes=core?result.core_module_object_bytes:result.module_object_bytes;
        auto& exports=core?result.core_module_exports:result.module_exports;
        auto& records=core?result.core_module_records:result.module_records;
        if(!read_module(core?"cx.core.bmi":"cx.sdk.bmi",bmi_image,bmi_bytes))
            return reject("native SDK module BMI is missing, linked or not a bounded complete regular file");
        if(!read_module(core?"cx.core.obj":"cx.sdk.obj",object_image,object_bytes))
            return reject("native SDK module object is missing, linked or not a bounded complete regular file");
        std::string module_error;
        if(!validate_native_sdk_module(bmi_image,object_image,exports,records,module_error,core))
            return reject("native SDK module: "+module_error);
        auto& bmi_path=core?result.core_module_bmi:result.module_bmi;
        auto& object_path=core?result.core_module_object:result.module_object;
        bmi_path=root+"/"+own_sdk_text(core?kCoreModuleBmiPath:kModuleBmiPath);
        object_path=root+"/"+own_sdk_text(core?kCoreModuleObjectPath:kModuleObjectPath);
        if(core)result.core_module_selected=true;else result.modules_selected=true;
    }
    if(select_system || select_network) {
        const bool network=select_network;
        auto& header_files=network?result.network_header_files:result.system_header_files;
        auto& header_bytes=network?result.network_header_bytes:result.system_header_bytes;
        auto& header_extent=network?result.network_header_extent_bytes:result.system_header_extent_bytes;
        auto& archive_bytes=network?result.network_archive_bytes:result.system_archive_bytes;
        auto& archive_members=network?result.network_archive_members:result.system_archive_members;
        auto& archive_image=network?result.network_archive_image:result.system_archive_image;
        const auto header_path=network?kNetworkHeaderPath:kSystemHeaderPath;
        const auto include_path=network?kNetworkIncludePath:kSystemIncludePath;
        const auto archive_path=network?kNetworkArchivePath:kSystemArchivePath;
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native selected runtime component directory is unavailable or linked");
        auto system=directory(cxc,network?"network":"system",result);
        if(!system.valid())return reject("native selected runtime component is unavailable or linked");
        auto include=directory(system,"include",result);
        if(!include.valid())return reject("native selected runtime include directory unavailable or linked");
        auto headers=directory(include,"cxc",result);
        if(!headers.valid())return reject("native selected runtime header directory unavailable or linked");
        PinnedReadMetadata st{};
        auto header=pin_regular(headers,network?"network.h":"system.h",st,result);
        if(!header.pinned() || st.size<=0 || static_cast<uint64_t>(st.size)>kHeaderLimit)
            return reject("native selected runtime header missing, linked or not bounded");
        header_files=1;
        if(consume) {
            const bool opened=open_verified(header,st,result,kHeaderLimit)==0;
            if(!opened || st.size<=0 || static_cast<uint64_t>(st.size)>kHeaderLimit)
                return reject("cannot read pinned native selected runtime header");
            std::string text(static_cast<size_t>(st.size),'\0');
            if(!read_exact(header,text.data(),text.size(),header_bytes) ||
               !at_eof(header,header_bytes))
                return reject("cannot read complete native selected runtime header");
            result.header_inputs.push_back({root+"/"+own_sdk_text(header_path),
                std::move(text),static_cast<uint64_t>(st.device),static_cast<uint64_t>(st.inode)});
        }
        header_extent=static_cast<uint64_t>(st.size);
        PinnedReadMetadata ar{};
        auto archive=ordinary(system,network?"libcxrt-loopback.a":"libcxrt-system.a",ar,result,kArchiveLimit);
        if(!archive.readable()||ar.size<=0||static_cast<uint64_t>(ar.size)>kArchiveLimit)
            return reject("native selected runtime archive missing, linked or not bounded");
        std::vector<uint8_t> image(static_cast<size_t>(ar.size));
        if(!read_exact(archive,reinterpret_cast<char*>(image.data()),image.size(),archive_bytes) ||
           !at_eof(archive,archive_bytes))
            return reject("cannot read complete bounded Native selected runtime archive");
        std::string error;
        if(!validate_native_sdk_archive(image,archive_members,error,!network,network))
            return reject("native selected runtime archive: "+error);
        if(consume)archive_image=std::move(image);
        (network?result.network_header:result.system_header)=root+"/"+own_sdk_text(header_path);
        (network?result.network_include_dir:result.system_include_dir)=root+"/"+own_sdk_text(include_path);
        (network?result.network_archive:result.system_archive)=root+"/"+own_sdk_text(archive_path);
        if(network)result.network_selected=true;else result.system_selected=true;
    }
    if(select_errno) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native freestanding errno directory is unavailable");
        auto component=directory(cxc,"freestanding-errno",result);
        if(!component.valid())return reject("native freestanding errno component is unavailable");
        auto include=directory(component,"include",result);
        if(!include.valid())return reject("native freestanding errno include is unavailable");
        auto cx=directory(include,"cx",result);
        if(!cx.valid())return reject("native freestanding errno cx namespace unavailable");
        for(const char* raw:kNativeSdkErrnoHeaderNames) {
            const std::string_view name(raw);
            const bool nested=name.starts_with("cx/");
            const auto leaf=own_sdk_text(nested?name.substr(3):name);
            PinnedReadMetadata st{};
            auto pinned=pin_regular(nested?cx:include,leaf,st,result);
            if(!pinned.pinned()||st.size<=0||uint64_t(st.size)>kHeaderLimit)
                return reject("native freestanding errno header missing, linked or not bounded: "+own_sdk_text(name));
            if(consume) {
                const bool opened=open_verified(pinned,st,result,kHeaderLimit)==0;
                if(!opened||st.size<=0||uint64_t(st.size)>kHeaderLimit)return reject("cannot read pinned freestanding errno header");
                std::string text(static_cast<size_t>(st.size),'\0');
                if(!read_exact(pinned,text.data(),text.size(),result.errno_header_bytes)||!at_eof(pinned,result.errno_header_bytes))
                    return reject("cannot read complete freestanding errno header");
                result.header_inputs.push_back({root+"/"+own_sdk_text(kErrnoIncludePrefix)+raw,std::move(text),uint64_t(st.device),uint64_t(st.inode)});
            }
            ++result.errno_header_files;
            result.errno_header_extent_bytes+=uint64_t(st.size);
        }
        PinnedReadMetadata ar{};
        auto archive=ordinary(component,"libcxrt-errno.a",ar,result,kArchiveLimit);
        if(!archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding errno archive is not bounded");
        std::vector<uint8_t> image(static_cast<size_t>(ar.size));
        if(!read_exact(archive,reinterpret_cast<char*>(image.data()),image.size(),result.errno_archive_bytes)||!at_eof(archive,result.errno_archive_bytes))
            return reject("cannot read complete freestanding errno archive");
        std::string error;
        if(!validate_native_sdk_archive(image,result.errno_archive_members,error,false,false,true))return reject(error);
        if(consume)result.errno_archive_image=std::move(image);
        result.errno_include_dir=root+"/"+own_sdk_text(kErrnoIncludePrefix.substr(0,kErrnoIncludePrefix.size()-1));
        result.errno_archive=root+"/"+own_sdk_text(kErrnoArchivePath);
        result.errno_selected=true;
    }
    // Selected freestanding headers are only opened for this exact closure.
    // Standalone header selection never probes the stdio or errno archive.
    const auto read_selected_headers=[&](const PinnedReadDirectory& component,const char* const* names,size_t count,
            std::string_view prefix,uint64_t& files,uint64_t& bytes,uint64_t& extent) {
        auto include=directory(component,"include",result);
        if(!include.valid())return false;
        auto cx=directory(include,"cx",result);
        if(!cx.valid())return false;
        for(size_t i=0;i<count;++i) {
            std::string_view name(names[i]);
            const bool nested=name.starts_with("cx/");
            if(nested)name.remove_prefix(3);
            // Names come from the selected component table. Pin each
            // subdirectory individually, without following symlinks or
            // handing a compound path to the single-component ABI.
            const PinnedReadDirectory* parent=nested?&cx:&include;
            PinnedReadDirectory owned;
            for(;;) {
                const size_t slash=name.find('/');
                if(slash==std::string_view::npos)break;
                const auto piece=name.substr(0,slash);
                if(piece.empty()||piece=="."||piece=="..")return false;
                auto next=directory(*parent,own_sdk_text(piece),result);
                if(!next.valid())return false;
                owned=std::move(next);
                parent=&owned;
                name.remove_prefix(slash+1);
            }
            if(name.empty()||name=="."||name=="..")return false;
            PinnedReadMetadata st{};
            auto pinned=pin_regular(*parent,own_sdk_text(name),st,result);
            if(!pinned.pinned()||st.size<=0||uint64_t(st.size)>kHeaderLimit)
                return false;
            if(consume) {
                const bool opened=open_verified(pinned,st,result,kHeaderLimit)==0;
                if(!opened||st.size<=0||uint64_t(st.size)>kHeaderLimit)return false;
                std::string text(static_cast<size_t>(st.size),'\0');
                if(!read_exact(pinned,text.data(),text.size(),bytes)||!at_eof(pinned,bytes))return false;
                result.header_inputs.push_back({root+"/"+own_sdk_text(prefix)+names[i],std::move(text),uint64_t(st.device),uint64_t(st.inode)});
            }
            ++files;extent+=uint64_t(st.size);
        }
        return true;
    };
    if(select_stdio) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native freestanding stdio directory is unavailable");
        auto component=directory(cxc,"freestanding-stdio",result);
        if(!component.valid()||!read_selected_headers(component,kNativeSdkStdioHeaderNames,kNativeSdkStdioHeaderCount,
              kStdioIncludePrefix,result.stdio_header_files,result.stdio_header_bytes,result.stdio_header_extent_bytes))
            return reject("native freestanding stdio header missing, linked or not bounded");
        PinnedReadMetadata ar{};
        auto archive=ordinary(component,"libcxrt-stdio.a",ar,result,kArchiveLimit);
        if(!archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding stdio archive is not bounded");
        std::vector<uint8_t> image(static_cast<size_t>(ar.size));
        if(!read_exact(archive,reinterpret_cast<char*>(image.data()),image.size(),result.stdio_archive_bytes)||!at_eof(archive,result.stdio_archive_bytes))
            return reject("cannot read complete freestanding stdio archive");
        std::string error;
        if(!validate_native_sdk_stdio_archive(image,result.stdio_archive_members,error))return reject(error);
        if(consume)result.stdio_archive_image=std::move(image);
        result.stdio_include_dir=root+"/"+own_sdk_text(kStdioIncludePrefix.substr(0,kStdioIncludePrefix.size()-1));
        result.stdio_archive=root+"/"+own_sdk_text(kStdioArchivePath);
        result.stdio_selected=true;
    }
    if(select_freestanding_headers) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native freestanding headers directory is unavailable");
        auto component=directory(cxc,"freestanding-headers",result);
        if(!component.valid()||!read_selected_headers(component,kNativeSdkFreestandingHeaderNames,kNativeSdkFreestandingHeaderCount,
              kFreestandingIncludePrefix,result.freestanding_header_files,result.freestanding_header_bytes,result.freestanding_header_extent_bytes))
            return reject("native freestanding bounded header missing, linked or not bounded");
        result.freestanding_include_dir=root+"/"+own_sdk_text(kFreestandingIncludePrefix.substr(0,kFreestandingIncludePrefix.size()-1));
        result.freestanding_headers_selected=true;
    }
    if(select_cstdlib) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native freestanding cstdlib directory is unavailable");
        auto component=directory(cxc,"freestanding-cstdlib",result);
        if(!component.valid()||!read_selected_headers(component,kNativeSdkCstdlibHeaderNames,kNativeSdkCstdlibHeaderCount,
              kCstdlibIncludePrefix,result.cstdlib_header_files,result.cstdlib_header_bytes,result.cstdlib_header_extent_bytes))
            return reject("native freestanding cstdlib header missing, linked or not bounded");
        PinnedReadMetadata ar{};
        auto archive=ordinary(component,"libcxrt-cstdlib.a",ar,result,kArchiveLimit);
        if(!archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding cstdlib archive is not bounded");
        std::vector<uint8_t> image(static_cast<size_t>(ar.size));
        if(!read_exact(archive,reinterpret_cast<char*>(image.data()),image.size(),result.cstdlib_archive_bytes)||!at_eof(archive,result.cstdlib_archive_bytes))
            return reject("cannot read complete freestanding cstdlib archive");
        std::string error;
        if(!validate_native_sdk_cstdlib_archive(image,result.cstdlib_archive_members,error))return reject(error);
        if(consume)result.cstdlib_archive_image=std::move(image);
        result.cstdlib_include_dir=root+"/"+own_sdk_text(kCstdlibIncludePrefix.substr(0,kCstdlibIncludePrefix.size()-1));
        result.cstdlib_archive=root+"/"+own_sdk_text(kCstdlibArchivePath);
        result.cstdlib_selected=true;
    }
    if(select_cstdlib) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native freestanding output directory is unavailable");
        auto component=directory(cxc,"freestanding-output",result);
        if(!component.valid()||!read_selected_headers(component,kNativeSdkOutputHeaderNames,kNativeSdkOutputHeaderCount,
              kOutputIncludePrefix,result.output_header_files,result.output_header_bytes,result.output_header_extent_bytes))
            return reject("native freestanding output header missing, linked or not bounded");
        PinnedReadMetadata ar{};
        auto archive=ordinary(component,"libcxrt-output.a",ar,result,kArchiveLimit);
        if(!archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding output archive is not bounded");
        std::vector<uint8_t> image(static_cast<size_t>(ar.size));
        if(!read_exact(archive,reinterpret_cast<char*>(image.data()),image.size(),result.output_archive_bytes)||!at_eof(archive,result.output_archive_bytes))
            return reject("cannot read complete freestanding output archive");
        std::string error;
        if(!validate_native_sdk_output_archive(image,result.output_archive_members,error))return reject(error);
        if(consume)result.output_archive_image=std::move(image);
        result.output_include_dir=root+"/"+own_sdk_text(kOutputIncludePrefix.substr(0,kOutputIncludePrefix.size()-1));
        result.output_archive=root+"/"+own_sdk_text(kOutputArchivePath);
        result.output_selected=true;
    }
    if(select_cstdlib) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native freestanding string directory is unavailable");
        auto component=directory(cxc,"freestanding-string",result);
        if(!component.valid()||!read_selected_headers(component,kNativeSdkStringHeaderNames,kNativeSdkStringHeaderCount,
              kStringIncludePrefix,result.string_header_files,result.string_header_bytes,result.string_header_extent_bytes))
            return reject("native freestanding string header missing, linked or not bounded");
        result.string_include_dir=root+"/"+own_sdk_text(kStringIncludePrefix.substr(0,kStringIncludePrefix.size()-1));
        result.string_selected=true;
    }
    if(select_cstdlib) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native freestanding functional directory is unavailable");
        auto component=directory(cxc,"freestanding-functional",result);
        if(!component.valid()||!read_selected_headers(component,kNativeSdkFunctionalHeaderNames,kNativeSdkFunctionalHeaderCount,
              kFunctionalIncludePrefix,result.functional_header_files,result.functional_header_bytes,result.functional_header_extent_bytes))
            return reject("native freestanding functional header missing, linked or not bounded");
        PinnedReadMetadata ar{};
        auto archive=ordinary(component,"libcxrt-functional.a",ar,result,kArchiveLimit);
        if(!archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding functional archive is not bounded");
        std::vector<uint8_t> image(static_cast<size_t>(ar.size));
        if(!read_exact(archive,reinterpret_cast<char*>(image.data()),image.size(),result.functional_archive_bytes)||!at_eof(archive,result.functional_archive_bytes))
            return reject("cannot read complete freestanding functional archive");
        std::string error;
        if(!validate_native_sdk_functional_archive(image,result.functional_archive_members,error))return reject(error);
        if(consume)result.functional_archive_image=std::move(image);
        result.functional_include_dir=root+"/"+own_sdk_text(kFunctionalIncludePrefix.substr(0,kFunctionalIncludePrefix.size()-1));
        result.functional_archive=root+"/"+own_sdk_text(kFunctionalArchivePath);
        result.functional_selected=true;
        auto vector=directory(cxc,"freestanding-vector",result);
        if(!vector.valid()||!read_selected_headers(vector,kNativeSdkVectorHeaderNames,kNativeSdkVectorHeaderCount,
             kVectorIncludePrefix,result.vector_header_files,result.vector_header_bytes,result.vector_header_extent_bytes))
            return reject("native freestanding vector header missing, linked or not bounded");
        result.vector_include_dir=root+"/"+own_sdk_text(kVectorIncludePrefix.substr(0,kVectorIncludePrefix.size()-1));
        result.vector_selected=true;
    }
    if(select_cstdlib) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native freestanding platform directory is unavailable");
        auto component=directory(cxc,"freestanding-platform",result);
        if(!component.valid()||!read_selected_headers(component,kNativeSdkPlatformHeaderNames,kNativeSdkPlatformHeaderCount,
              kPlatformIncludePrefix,result.platform_header_files,result.platform_header_bytes,result.platform_header_extent_bytes))
            return reject("native freestanding platform header missing, linked or not bounded");
        PinnedReadMetadata ar{};
        auto archive=ordinary(component,"libcxrt-platform.a",ar,result,kArchiveLimit);
        if(!archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding platform archive is not bounded");
        std::vector<uint8_t> image(static_cast<size_t>(ar.size));
        if(!read_exact(archive,reinterpret_cast<char*>(image.data()),image.size(),result.platform_archive_bytes)||!at_eof(archive,result.platform_archive_bytes))
            return reject("cannot read complete freestanding platform archive");
        std::string error;
        if(!validate_native_sdk_platform_archive(image,result.platform_archive_members,error))return reject(error);
        if(consume)result.platform_archive_image=std::move(image);
        result.platform_include_dir=root+"/"+own_sdk_text(kPlatformIncludePrefix.substr(0,kPlatformIncludePrefix.size()-1));
        result.platform_archive=root+"/"+own_sdk_text(kPlatformArchivePath);
        result.platform_selected=true;
    }
    if(select_cstdlib) {
        auto cxc=directory(lib,"cxc",result);
        if(!cxc.valid())return reject("native freestanding process/memory directory is unavailable");
        auto process=directory(cxc,"freestanding-process",result);
        if(!process.valid()||!read_selected_headers(process,kNativeSdkProcessHeaderNames,kNativeSdkProcessHeaderCount,
              kProcessIncludePrefix,result.process_header_files,result.process_header_bytes,result.process_header_extent_bytes))
            return reject("native freestanding process header missing, linked or not bounded");
        PinnedReadMetadata ar{};
        auto process_archive=ordinary(process,"libcxrt-process.a",ar,result,kArchiveLimit);
        if(!process_archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding process archive is not bounded");
        std::vector<uint8_t> process_image(static_cast<size_t>(ar.size));
        if(!read_exact(process_archive,reinterpret_cast<char*>(process_image.data()),process_image.size(),result.process_archive_bytes)||!at_eof(process_archive,result.process_archive_bytes))
            return reject("cannot read complete freestanding process archive");
        std::string error;
        if(!validate_native_sdk_process_archive(process_image,result.process_archive_members,error))return reject(error);
        if(consume)result.process_archive_image=std::move(process_image);
        result.process_include_dir=root+"/"+own_sdk_text(kProcessIncludePrefix.substr(0,kProcessIncludePrefix.size()-1));
        result.process_archive=root+"/"+own_sdk_text(kProcessArchivePath);
        result.process_selected=true;
        auto memory=directory(cxc,"freestanding-memory",result);
        if(!memory.valid()||!read_selected_headers(memory,kNativeSdkMemoryHeaderNames,kNativeSdkMemoryHeaderCount,
             kMemoryIncludePrefix,result.memory_header_files,result.memory_header_bytes,result.memory_header_extent_bytes))
            return reject("native freestanding memory header missing, linked or not bounded");
        auto memory_archive=ordinary(memory,"libcxrt-memory.a",ar,result,kArchiveLimit);
        if(!memory_archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding memory archive is not bounded");
        std::vector<uint8_t> memory_image(static_cast<size_t>(ar.size));
        if(!read_exact(memory_archive,reinterpret_cast<char*>(memory_image.data()),memory_image.size(),result.memory_archive_bytes)||!at_eof(memory_archive,result.memory_archive_bytes))
            return reject("cannot read complete freestanding memory archive");
        if(!validate_native_sdk_memory_archive(memory_image,result.memory_archive_members,error))return reject(error);
        if(consume)result.memory_archive_image=std::move(memory_image);
        result.memory_include_dir=root+"/"+own_sdk_text(kMemoryIncludePrefix.substr(0,kMemoryIncludePrefix.size()-1));
        result.memory_archive=root+"/"+own_sdk_text(kMemoryArchivePath);
        result.memory_selected=true;
        auto stdexcept=directory(cxc,"freestanding-stdexcept",result);
        if(!stdexcept.valid()||!read_selected_headers(stdexcept,kNativeSdkStdexceptHeaderNames,kNativeSdkStdexceptHeaderCount,
             kStdexceptIncludePrefix,result.stdexcept_header_files,result.stdexcept_header_bytes,result.stdexcept_header_extent_bytes))
            return reject("native freestanding stdexcept header missing, linked or not bounded");
        auto stdexcept_archive=ordinary(stdexcept,"libcxrt-stdexcept.a",ar,result,kArchiveLimit);
        if(!stdexcept_archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding stdexcept archive is not bounded");
        std::vector<uint8_t> stdexcept_image(static_cast<size_t>(ar.size));
        if(!read_exact(stdexcept_archive,reinterpret_cast<char*>(stdexcept_image.data()),stdexcept_image.size(),result.stdexcept_archive_bytes)||!at_eof(stdexcept_archive,result.stdexcept_archive_bytes))
            return reject("cannot read complete freestanding stdexcept archive");
        if(!validate_native_sdk_stdexcept_archive(stdexcept_image,result.stdexcept_archive_members,error))return reject(error);
        if(consume)result.stdexcept_archive_image=std::move(stdexcept_image);
        result.stdexcept_include_dir=root+"/"+own_sdk_text(kStdexceptIncludePrefix.substr(0,kStdexceptIncludePrefix.size()-1));
        result.stdexcept_archive=root+"/"+own_sdk_text(kStdexceptArchivePath);
        result.stdexcept_selected=true;
        auto worker=directory(cxc,"freestanding-worker",result);
        if(!worker.valid()||!read_selected_headers(worker,kNativeSdkWorkerHeaderNames,kNativeSdkWorkerHeaderCount,
             kWorkerIncludePrefix,result.worker_header_files,result.worker_header_bytes,result.worker_header_extent_bytes))
            return reject("native freestanding worker header missing, linked or not bounded");
        auto worker_archive=ordinary(worker,"libcxrt-worker.a",ar,result,kArchiveLimit);
        if(!worker_archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding worker archive is not bounded");
        std::vector<uint8_t> worker_image(static_cast<size_t>(ar.size));
        if(!read_exact(worker_archive,reinterpret_cast<char*>(worker_image.data()),worker_image.size(),result.worker_archive_bytes)||!at_eof(worker_archive,result.worker_archive_bytes))
            return reject("cannot read complete freestanding worker archive");
        if(!validate_native_sdk_worker_archive(worker_image,result.worker_archive_members,error))return reject(error);
        if(consume)result.worker_archive_image=std::move(worker_image);
        result.worker_include_dir=root+"/"+own_sdk_text(kWorkerIncludePrefix.substr(0,kWorkerIncludePrefix.size()-1));
        result.worker_archive=root+"/"+own_sdk_text(kWorkerArchivePath);
        result.worker_selected=true;
        auto system_error=directory(cxc,"freestanding-system-error",result);
        if(!system_error.valid()||!read_selected_headers(system_error,kNativeSdkSystemErrorHeaderNames,kNativeSdkSystemErrorHeaderCount,
             kSystemErrorIncludePrefix,result.system_error_header_files,result.system_error_header_bytes,result.system_error_header_extent_bytes))
            return reject("native freestanding system_error header missing, linked or not bounded");
        auto system_error_archive=ordinary(system_error,"libcxrt-system-error.a",ar,result,kArchiveLimit);
        if(!system_error_archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding system_error archive is not bounded");
        std::vector<uint8_t> system_error_image(static_cast<size_t>(ar.size));
        if(!read_exact(system_error_archive,reinterpret_cast<char*>(system_error_image.data()),system_error_image.size(),result.system_error_archive_bytes)||!at_eof(system_error_archive,result.system_error_archive_bytes))
            return reject("cannot read complete freestanding system_error archive");
        if(!validate_native_sdk_system_error_archive(system_error_image,result.system_error_archive_members,error))return reject(error);
        if(consume)result.system_error_archive_image=std::move(system_error_image);
        result.system_error_include_dir=root+"/"+own_sdk_text(kSystemErrorIncludePrefix.substr(0,kSystemErrorIncludePrefix.size()-1));
        result.system_error_archive=root+"/"+own_sdk_text(kSystemErrorArchivePath);
        result.system_error_selected=true;
        auto fs_paths=directory(cxc,"freestanding-fs-paths",result);
        if(!fs_paths.valid()||!read_selected_headers(fs_paths,kNativeSdkFsPathsHeaderNames,kNativeSdkFsPathsHeaderCount,
             kFsPathsIncludePrefix,result.fs_paths_header_files,result.fs_paths_header_bytes,result.fs_paths_header_extent_bytes))
            return reject("native freestanding fs_paths header missing, linked or not bounded");
        auto fs_paths_archive=ordinary(fs_paths,"libcxrt-fs-paths.a",ar,result,kArchiveLimit);
        if(!fs_paths_archive.readable()||ar.size<=0||uint64_t(ar.size)>kArchiveLimit)return reject("native freestanding fs_paths archive is not bounded");
        std::vector<uint8_t> fs_paths_image(static_cast<size_t>(ar.size));
        if(!read_exact(fs_paths_archive,reinterpret_cast<char*>(fs_paths_image.data()),fs_paths_image.size(),result.fs_paths_archive_bytes)||!at_eof(fs_paths_archive,result.fs_paths_archive_bytes))
            return reject("cannot read complete freestanding fs_paths archive");
        if(!validate_native_sdk_fs_paths_archive(fs_paths_image,result.fs_paths_archive_members,error))return reject(error);
        if(consume)result.fs_paths_archive_image=std::move(fs_paths_image);
        result.fs_paths_include_dir=root+"/"+own_sdk_text(kFsPathsIncludePrefix.substr(0,kFsPathsIncludePrefix.size()-1));
        result.fs_paths_archive=root+"/"+own_sdk_text(kFsPathsArchivePath);
        result.fs_paths_selected=true;
    }
    result.root=root;result.manifest=root+"/share/cxc/sdk.json";
    result.driver=root+"/bin/cxc";result.sysroot=root+"/sysroot";
    result.include_dir=root+"/sysroot/usr/include";
    result.runtime_archive=root+"/"+own_sdk_text(kArchivePath);
    result.headers_dir=true;result.libraries_dir=true;
    return result;
#else
    (void)root;(void)expected_version;(void)consume;(void)select_modules;(void)select_core_headers;(void)select_core_module;(void)select_system;(void)select_network;(void)select_errno;(void)select_stdio;(void)select_freestanding_headers;
    return reject("native minimal SDK discovery currently requires Linux x86-64");
#endif
}

} // namespace driver

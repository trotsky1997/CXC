// SPDX-License-Identifier: Apache-2.0
#include "kernel.hpp"
namespace {
#include "native_descriptor_linux.hpp"
}
#include "include/cx/native_platform_linux.hpp"

namespace {
constexpr int invalid=-22,overflow=-75;
constexpr long at_cwd=-100, at_removedir=0x200;
constexpr long capture_flags=2|0100|0200|02000000;
// Actual Linux x86-64 kernel stat layout, same fields as system_foundation.
// No exposed struct stat compatibility or unverified target layout.
struct KernelStat {
    unsigned long dev,ino,links; unsigned mode,uid,gid,pad;
    unsigned long special; long size,block_size,blocks;
    unsigned long at,an,mt,mn,ct,cn; long reserved[3];
};
static_assert(sizeof(KernelStat)==144 && alignof(KernelStat)==8 &&
              __builtin_offsetof(KernelStat,mode)==24);

bool valid_path(const char* path,std::size_t extent) noexcept {
    if(!path || extent<2 || extent>cx::native::capture_path_max_extent) return false;
    if(path[extent-1]!=0) return false;
    for(std::size_t i=0;i<extent-1;++i) if(!path[i]) return false;
    return true;
}
}
namespace cx::native {
long read_executable_path(char* destination,std::size_t capacity) noexcept {
    if(!destination || !capacity || capacity>executable_path_max_bytes) return invalid;
    return kernel(267,at_cwd,reinterpret_cast<long>("/proc/self/exe"),
                  reinterpret_cast<long>(destination),static_cast<long>(capacity));
}
int is_executable(const char* path,std::size_t extent) noexcept {
    if(!valid_path(path,extent)) return invalid;
    KernelStat status;
    const long stat_result=kernel(262,at_cwd,reinterpret_cast<long>(path),reinterpret_cast<long>(&status),0);
    if(stat_result<0) return cxc_native_descriptor::checked_descriptor_result(stat_result);
    constexpr unsigned mode_mask=0170000, regular_mode=0100000;
    if((status.mode&mode_mask)!=regular_mode) return 0;
    const long access_result=kernel(21,reinterpret_cast<long>(path),1);
    return access_result<0?cxc_native_descriptor::checked_descriptor_result(access_result):1;
}
int open_capture(const char* path,std::size_t extent) noexcept {
    if(!valid_path(path,extent)) return invalid;
    const long opened=kernel(257,at_cwd,reinterpret_cast<long>(path),capture_flags,0600);
    if(opened<0) return cxc_native_descriptor::checked_descriptor_result(opened);
    if(opened>2147483647L) {
        // Unrepresentable descriptor cannot be handed to the caller.
        (void)kernel(3,opened);
        return overflow;
    }
    int descriptor=cxc_native_descriptor::checked_descriptor_result(opened);
    if(descriptor>=3) return descriptor;
    const int copy=cxc_native_descriptor::duplicate_cloexec(descriptor);
    (void)cxc_native_descriptor::close_owned(descriptor);
    return copy;
}
int close_capture(int& descriptor) noexcept {
    return cxc_native_descriptor::close_owned(descriptor);
}
int remove_capture_file(const char* path,std::size_t extent) noexcept {
    if(!valid_path(path,extent)) return invalid;
    return cxc_native_descriptor::checked_descriptor_result(kernel(263,at_cwd,reinterpret_cast<long>(path),0));
}
int remove_capture_directory(const char* path,std::size_t extent) noexcept {
    if(!valid_path(path,extent)) return invalid;
    return cxc_native_descriptor::checked_descriptor_result(kernel(263,at_cwd,reinterpret_cast<long>(path),at_removedir));
}
}

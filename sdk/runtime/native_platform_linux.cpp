// SPDX-License-Identifier: Apache-2.0
#include "kernel.hpp"
#include "native_clock_linux.hpp"
#include "peak_rss_value.hpp"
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
int nofollow_regular(const char* path,bool absent_allowed) noexcept {
    KernelStat status;
    constexpr long nofollow=0x100;
    const long result=kernel(262,at_cwd,reinterpret_cast<long>(path),reinterpret_cast<long>(&status),nofollow);
    if(result==-2&&absent_allowed)return 1;
    if(result<0)return cxc_native_descriptor::checked_descriptor_result(result);
    return (status.mode&0170000)==0100000?1:0;
}
bool stage_character(char c) noexcept {
    return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';
}
bool matching_stage(const char* staged,std::size_t sn,const char* target,std::size_t tn) noexcept {
    if(!valid_path(staged,sn)||!valid_path(target,tn)||target[tn-2]=='/')return false;
    // Preserve the caller's exact parent spelling. The default relative
    // parent is ./; absolute/root/repeated separators remain counted.
    std::size_t prefix=0;
    for(std::size_t i=0;i+1<tn;++i)if(target[i]=='/')prefix=i+1;
    const char* parent=target;
    if(!prefix){parent="./";prefix=2;}
    constexpr char label[]=".cxc-output-";
    constexpr char leaf[]="/payload";
    constexpr std::size_t random_size=6;
    if(sn!=prefix+sizeof(label)-1+random_size+sizeof(leaf))return false;
    std::size_t at=0;
    for(;at<prefix;++at)if(staged[at]!=parent[at])return false;
    for(std::size_t i=0;i<sizeof(label)-1;++i,++at)if(staged[at]!=label[i])return false;
    for(std::size_t i=0;i<random_size;++i,++at)if(!stage_character(staged[at]))return false;
    for(std::size_t i=0;i<sizeof(leaf);++i,++at)if(staged[at]!=leaf[i])return false;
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
int output_destination_allowed(const char* path,std::size_t extent) noexcept {
    if(!valid_path(path,extent)||path[extent-2]=='/')return invalid;
    return nofollow_regular(path,true);
}
int publish_staged_output(const char* staged,std::size_t staged_extent,
                          const char* target,std::size_t target_extent) noexcept {
    if(!matching_stage(staged,staged_extent,target,target_extent))return invalid;
    const int source=nofollow_regular(staged,false);
    if(source!=1)return source<0?source:invalid;
    const int destination=nofollow_regular(target,true);
    if(destination!=1)return destination<0?destination:invalid;
    return cxc_native_descriptor::checked_descriptor_result(
        kernel(264,at_cwd,reinterpret_cast<long>(staged),at_cwd,reinterpret_cast<long>(target)));
}
int retain_output_backup(const char* target,std::size_t target_extent,
                         const char* staged,std::size_t staged_extent) noexcept {
    if(!matching_stage(staged,staged_extent,target,target_extent))return invalid;
    const int source=nofollow_regular(target,false);
    if(source!=1)return source<0?source:invalid;
    // linkat with no follow flag. The caller owns the private stage
    // directory and checks the retained identity before publication.
    return cxc_native_descriptor::checked_descriptor_result(
        kernel(265,at_cwd,reinterpret_cast<long>(target),at_cwd,reinterpret_cast<long>(staged),0));
}
bool read_monotonic_ns(unsigned long long& nanoseconds) noexcept {
    return cxc_native_clock::read_linux_clock(1,nanoseconds);
}
bool read_realtime_seconds(long long& seconds) noexcept {
    cxc_native_clock::KernelTimespec value{};
    if(!cxc_native_clock::read_linux_timespec(0,value))return false;
    seconds=static_cast<long long>(value.seconds);
    return true;
}
bool read_peak_rss_kib(unsigned long long& kib) noexcept {
    // Actual x86-64 kernel rusage layout: two timevals and fourteen longs.
    // RUSAGE_SELF only, no setter, no child/thread selector or other metric.
    struct KernelTimeval {long seconds,microseconds;};
    struct KernelRusage {KernelTimeval user,system;long maxrss,other[13];};
    static_assert(sizeof(KernelTimeval)==16&&sizeof(KernelRusage)==144&&alignof(KernelRusage)==8&&
                  __builtin_offsetof(KernelRusage,maxrss)==32);
    KernelRusage actual{};
    if(kernel(98,0,reinterpret_cast<long>(&actual))!=0)return false;
    return cxc_native_resource::checked_peak_rss_kib(actual.maxrss,kib);
}
int read_stack_soft_limit(unsigned long long& bytes) noexcept {
    // Linux x86-64 kernel rlimit64 ABI, not a host struct or generic
    // resource interface. pid=0 is this process, RLIMIT_STACK=3 and
    // new_limit=NULL ensures the syscall cannot change either limit.
    struct KernelRlimit64 {unsigned long long current,maximum;};
    static_assert(sizeof(KernelRlimit64)==16&&alignof(KernelRlimit64)==8&&
                  __builtin_offsetof(KernelRlimit64,current)==0&&
                  __builtin_offsetof(KernelRlimit64,maximum)==8);
    KernelRlimit64 actual{};
    const long result=kernel(302,0,3,0,reinterpret_cast<long>(&actual));
    if(result<0)return cxc_native_descriptor::checked_descriptor_result(result);
    if(result!=0)return invalid;
    bytes=actual.current;
    return 0;
}
}

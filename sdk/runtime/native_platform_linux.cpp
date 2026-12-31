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
int own_descriptor(long opened) noexcept {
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
    return own_descriptor(opened);
}
int open_read_input(const char* path,std::size_t extent) noexcept {
    if(!valid_path(path,extent)) return invalid;
    constexpr long read_flags=02000000|04000; // O_CLOEXEC | O_NONBLOCK
    long fd;
    do fd=kernel(257,at_cwd,reinterpret_cast<long>(path),read_flags,0); while(fd==-4);
    return own_descriptor(fd);
}
int regular_input_info(int descriptor,RegularInputInfo& output) noexcept {
    KernelStat status;
    long result;
    do result=kernel(5,descriptor,reinterpret_cast<long>(&status)); while(result==-4);
    if(result<0) return cxc_native_descriptor::checked_descriptor_result(result);
    if((status.mode&0170000)!=0100000 || status.size<0) return invalid;
    output.device=status.dev;
    output.inode=status.ino;
    output.size=static_cast<unsigned long>(status.size);
    return 0;
}
int set_executable_mode(const char* path,std::size_t extent) noexcept {
    if(!valid_path(path,extent)) return invalid;
    return cxc_native_descriptor::checked_descriptor_result(
        kernel(90,reinterpret_cast<long>(path),0755));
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
bool read_realtime_ns(unsigned long long& nanoseconds) noexcept {
    return cxc_native_clock::read_linux_clock(0,nanoseconds);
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

#define CX_NATIVE_LINUX_IO_PROVIDER 1
#include "include/cx/native_linux_io.hpp"
#undef CX_NATIVE_LINUX_IO_PROVIDER
// Linux x86-64 file operations. Each ABI has a fixed system call and typed
// arguments. No generic syscall forwarding or errno dependency in this object.
extern "C" {
long cx_linux_openat(int dir, const char* path, int flags, unsigned mode) noexcept {
    return kernel(257, dir, reinterpret_cast<long>(path), flags, mode);
}
long cx_linux_fcntl(int fd, int command, int value) noexcept {
    if((command<0 || command>4) && command!=1030)return -22;
    return kernel(72, fd, command, value);
}
long cx_linux_flock(int fd, int operation) noexcept {
    return kernel(73, fd, operation);
}
long cx_linux_fstat(int fd, struct stat* info) noexcept {
    return kernel(5, fd, reinterpret_cast<long>(info));
}
long cx_linux_fstatat(int dir, const char* path, struct stat* info, int flags) noexcept {
    return kernel(262, dir, reinterpret_cast<long>(path), reinterpret_cast<long>(info), flags);
}
long cx_linux_fchmod(int fd, unsigned mode) noexcept {
    return kernel(91, fd, mode);
}
long cx_linux_memfd_create(const char* label, unsigned flags) noexcept {
    return kernel(319, reinterpret_cast<long>(label), flags);
}
long cx_linux_read(int fd, void* buffer, unsigned long count) noexcept {
    return kernel(0, fd, reinterpret_cast<long>(buffer), count);
}
long cx_linux_write(int fd, const void* buffer, unsigned long count) noexcept {
    return kernel(1, fd, reinterpret_cast<long>(buffer), count);
}
long cx_linux_pread(int fd, void* buffer, unsigned long count, long position) noexcept {
    return kernel(17, fd, reinterpret_cast<long>(buffer), count, position);
}
long cx_linux_close(int fd) noexcept {
    return kernel(3, fd);
}
long cx_linux_lseek(int fd, long offset, int origin) noexcept {
    return kernel(8, fd, offset, origin);
}
long cx_linux_fsync(int fd) noexcept {
    return kernel(74, fd);
}
long cx_linux_ftruncate(int fd, long size) noexcept {
    return kernel(77, fd, size);
}
long cx_linux_access(const char* path, int mode) noexcept {
    return kernel(21, reinterpret_cast<long>(path), mode);
}
long cx_linux_getcwd(char* path, unsigned long capacity) noexcept {
    return kernel(79, reinterpret_cast<long>(path), capacity);
}
long cx_linux_chdir(const char* path) noexcept {
    return kernel(80, reinterpret_cast<long>(path));
}
long cx_linux_unlink(const char* path) noexcept {
    return kernel(87, reinterpret_cast<long>(path));
}
long cx_linux_readlink(const char* path, char* buffer, unsigned long count) noexcept {
    return kernel(89, reinterpret_cast<long>(path), reinterpret_cast<long>(buffer), count);
}
long cx_linux_pipe2(int* fds, int flags) noexcept {
    return kernel(293, reinterpret_cast<long>(fds), flags);
}
long cx_linux_dup2(int input, int output) noexcept {
    return kernel(33, input, output);
}
long cx_linux_isatty(int fd) noexcept {
    unsigned attributes[9];
    return kernel(16, fd, 0x5401, reinterpret_cast<long>(attributes));
}
long cx_linux_getpid() noexcept {
    return kernel(39);
}
long cx_linux_getppid() noexcept {
    return kernel(110);
}
long cx_linux_getuid() noexcept {
    return kernel(102);
}
long cx_linux_geteuid() noexcept {
    return kernel(107);
}
long cx_linux_getgid() noexcept {
    return kernel(104);
}
long cx_linux_getegid() noexcept {
    return kernel(108);
}
}

namespace {
using LinuxHandler = cx::native::linux_io::handler_type;
struct LinuxAction {
    LinuxHandler handler;
    unsigned long flags;
    void(*restore)();
    unsigned long mask;
};
static_assert(sizeof(LinuxAction)==32 && __builtin_offsetof(LinuxAction,mask)==24);

// The kernel returns through the handler's caller with the frame immediately
// under rsp. A prologue or ordinary function call here would displace it.
__attribute__((naked)) void restore_signal_frame() noexcept {
    asm("mov $15, %rax\n\tsyscall");
}
}
extern "C" {
long cx_linux_getrandom(void* data,unsigned long count,unsigned flags) noexcept {
    return kernel(318,reinterpret_cast<long>(data),count,flags);
}
long cx_linux_waitpid(int pid,int* status,int options) noexcept {
    return kernel(61,pid,reinterpret_cast<long>(status),options,0);
}
long cx_linux_kill(int pid,int signal) noexcept {
    return kernel(62,pid,signal);
}
long cx_linux_gettid() noexcept {
    return kernel(186);
}
long cx_linux_tgkill(int pid,int tid,int signal) noexcept {
    return kernel(234,pid,tid,signal);
}
long cx_linux_signal(int number,LinuxHandler handler,LinuxHandler* previous) noexcept {
    if(number<=0 || number>64 || number==32 || number==33 ||
       handler==reinterpret_cast<LinuxHandler>(-1L) || !previous)return -22;
    // SA_RESTART | SA_RESTORER. Linux also blocks the delivered signal while
    // the handler runs. The kernel mask is eight bytes on x86-64.
    LinuxAction next{handler,0x14000000UL,&restore_signal_frame,1UL<<(number-1)};
    LinuxAction old;
    const long rc=kernel(13,number,reinterpret_cast<long>(&next),reinterpret_cast<long>(&old),8);
    if(rc==0)*previous=old.handler;
    return rc;
}
}

#include "native_linux_spawn.inc"

extern "C" {
long cx_linux_execve(const char* path,char* const* argv,char* const* envp) noexcept {
    return kernel(59,reinterpret_cast<long>(path),reinterpret_cast<long>(argv),reinterpret_cast<long>(envp));
}
long cx_linux_getdents64(int fd,void* data,unsigned long size) noexcept {
    return kernel(217,fd,reinterpret_cast<long>(data),size);
}
long cx_linux_chmod(const char* path,unsigned mode) noexcept {
    return kernel(90,reinterpret_cast<long>(path),mode);
}
long cx_linux_chmod_nofollow(const char* path,unsigned mode) noexcept {
    return kernel(452,-100,reinterpret_cast<long>(path),mode,0x100);
}
}

extern "C" {
long cx_linux_inotify_init1(int flags) noexcept {
    return kernel(294,flags);
}
long cx_linux_inotify_add_watch(int fd,const char* path,unsigned mask) noexcept {
    return kernel(254,fd,reinterpret_cast<long>(path),mask);
}
long cx_linux_set_parent_signal(int signal) noexcept {
    return kernel(157,1,signal);
}
long cx_linux_setpgid(int pid,int group) noexcept {
    return kernel(109,pid,group);
}
long cx_linux_fork() noexcept {
    return kernel(57);
}
long cx_linux_exit_group(int status) noexcept {
    return kernel(231,status);
}
// Only a file-backed data mapping, without fixed addresses, anonymous or
// executable mappings. The callers retain the exact extent for munmap.
long cx_linux_map_file(unsigned long size,int prot,int sharing,int fd,long offset) noexcept {
    if((prot&~3) || (sharing!=1 && sharing!=2))return -22;
    return kernel(9,0,size,prot,sharing,fd,offset);
}
long cx_linux_unmap_file(void* data,unsigned long size) noexcept {
    return kernel(11,reinterpret_cast<long>(data),size);
}
long cx_linux_sync_file(void* data,unsigned long size) noexcept {
    return kernel(26,reinterpret_cast<long>(data),size,4);
}
long cx_linux_willneed(int fd,long offset,long length) noexcept {
    return kernel(221,fd,offset,length,3);
}
}

// Fixed Linux socket operations. Only stream and datagram endpoints in
// the three address families used by CX are part of the selected surface.
extern "C" long cx_linux_socket(int family,int type,int protocol) noexcept {
    if(family!=1 && family!=2 && family!=10)return -97;
    const int kind=type & ~(04000|02000000);
    if(kind!=1 && kind!=2)return -94;
    if(protocol && (family==1 || protocol!=(kind==1?6:17)))return -93;
    return kernel(41,family,type,protocol);
}
extern "C" long cx_linux_socketpair(int family,int type,int protocol,int* sockets) noexcept {
    if(family!=1)return -97;
    const int kind=type & ~(04000|02000000);
    if(kind!=1 && kind!=2)return -94;
    if(protocol)return -93;
    return kernel(53,family,type,protocol,reinterpret_cast<long>(sockets));
}
extern "C" long cx_linux_connect(int fd,const sockaddr* address,unsigned length) noexcept {
    return kernel(42,fd,reinterpret_cast<long>(address),length);
}
extern "C" long cx_linux_bind(int fd,const sockaddr* address,unsigned length) noexcept {
    return kernel(49,fd,reinterpret_cast<long>(address),length);
}
extern "C" long cx_linux_listen(int fd,int backlog) noexcept {
    return kernel(50,fd,backlog);
}
extern "C" long cx_linux_accept4(int fd,sockaddr* address,unsigned* length,int flags) noexcept {
    return kernel(288,fd,reinterpret_cast<long>(address),reinterpret_cast<long>(length),flags);
}
extern "C" long cx_linux_getsockname(int fd,sockaddr* address,unsigned* length) noexcept {
    return kernel(51,fd,reinterpret_cast<long>(address),reinterpret_cast<long>(length));
}
extern "C" long cx_linux_getsockopt(int fd,int level,int option,void* data,unsigned* length) noexcept {
    if(level==1) {
        constexpr unsigned allowed=(1u<<2)|(1u<<20)|(1u<<21)|(1u<<4)|(1u<<17);
        if(unsigned(option)>21 || !(allowed & (1u<<option)))return -92;
    } else if(level!=6 || option!=1)return -92;
    return kernel(55,fd,level,option,reinterpret_cast<long>(data),reinterpret_cast<long>(length));
}
extern "C" long cx_linux_setsockopt(int fd,int level,int option,const void* data,unsigned length) noexcept {
    if(level==1) {
        constexpr unsigned allowed=(1u<<2)|(1u<<20)|(1u<<21);
        if(unsigned(option)>21 || !(allowed & (1u<<option)))return -92;
    } else if(level!=6 || option!=1)return -92;
    return kernel(54,fd,level,option,reinterpret_cast<long>(data),length);
}
extern "C" long cx_linux_shutdown(int fd,int how) noexcept {
    return kernel(48,fd,how);
}
extern "C" long cx_linux_sendto(int fd,const void* data,unsigned long size,int flags,const sockaddr* address,unsigned length) noexcept {
    return kernel(44,fd,reinterpret_cast<long>(data),size,flags,reinterpret_cast<long>(address),length);
}
extern "C" long cx_linux_recvfrom(int fd,void* data,unsigned long size,int flags,sockaddr* address,unsigned* length) noexcept {
    return kernel(45,fd,reinterpret_cast<long>(data),size,flags,reinterpret_cast<long>(address),reinterpret_cast<long>(length));
}
extern "C" long cx_linux_recvmsg(int fd,msghdr* message,int flags) noexcept {
    return kernel(47,fd,reinterpret_cast<long>(message),flags);
}

// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__)
#error "selected Linux file operations require Native freestanding Linux x86-64"
#endif
struct stat;
struct sockaddr;
struct msghdr;
namespace cx::native::linux_io { using handler_type = void(*)(int); }
extern "C" {
long cx_linux_socket(int family,int type,int protocol) noexcept;
long cx_linux_socketpair(int family,int type,int protocol,int* sockets) noexcept;
long cx_linux_connect(int fd,const sockaddr* address,unsigned length) noexcept;
long cx_linux_bind(int fd,const sockaddr* address,unsigned length) noexcept;
long cx_linux_listen(int fd,int backlog) noexcept;
long cx_linux_accept4(int fd,sockaddr* address,unsigned* length,int flags) noexcept;
long cx_linux_getsockname(int fd,sockaddr* address,unsigned* length) noexcept;
long cx_linux_getsockopt(int fd,int level,int option,void* data,unsigned* length) noexcept;
long cx_linux_setsockopt(int fd,int level,int option,const void* data,unsigned length) noexcept;
long cx_linux_shutdown(int fd,int how) noexcept;
long cx_linux_sendto(int fd,const void* data,unsigned long size,int flags,const sockaddr* address,unsigned length) noexcept;
long cx_linux_recvfrom(int fd,void* data,unsigned long size,int flags,sockaddr* address,unsigned* length) noexcept;
long cx_linux_recvmsg(int fd,msghdr* message,int flags) noexcept;
long cx_linux_openat(int dir, const char* path, int flags, unsigned mode) noexcept;
long cx_linux_fcntl(int fd, int command, int value) noexcept;
long cx_linux_flock(int fd, int operation) noexcept;
long cx_linux_fstat(int fd, struct stat* info) noexcept;
long cx_linux_fstatat(int dir, const char* path, struct stat* info, int flags) noexcept;
long cx_linux_fchmod(int fd, unsigned mode) noexcept;
long cx_linux_memfd_create(const char* label, unsigned flags) noexcept;
long cx_linux_read(int fd, void* buffer, unsigned long count) noexcept;
long cx_linux_write(int fd, const void* buffer, unsigned long count) noexcept;
long cx_linux_pread(int fd, void* buffer, unsigned long count, long position) noexcept;
long cx_linux_close(int fd) noexcept;
long cx_linux_lseek(int fd, long offset, int origin) noexcept;
long cx_linux_fsync(int fd) noexcept;
long cx_linux_ftruncate(int fd, long size) noexcept;
long cx_linux_access(const char* path, int mode) noexcept;
long cx_linux_getcwd(char* path, unsigned long capacity) noexcept;
long cx_linux_chdir(const char* path) noexcept;
long cx_linux_unlink(const char* path) noexcept;
long cx_linux_readlink(const char* path, char* buffer, unsigned long count) noexcept;
long cx_linux_pipe2(int* fds, int flags) noexcept;
long cx_linux_dup2(int input, int output) noexcept;
long cx_linux_isatty(int fd) noexcept;
long cx_linux_getpid() noexcept;
long cx_linux_getppid() noexcept;
long cx_linux_getuid() noexcept;
long cx_linux_geteuid() noexcept;
long cx_linux_getgid() noexcept;
long cx_linux_getegid() noexcept;
long cx_linux_execve(const char*,char* const*,char* const*) noexcept;
long cx_linux_getdents64(int,void*,unsigned long) noexcept;
long cx_linux_chmod(const char*,unsigned) noexcept;
long cx_linux_chmod_nofollow(const char*,unsigned) noexcept;
long cx_linux_inotify_init1(int flags) noexcept;
long cx_linux_inotify_add_watch(int fd,const char* path,unsigned mask) noexcept;
long cx_linux_set_parent_signal(int signal) noexcept;
long cx_linux_setpgid(int pid,int group) noexcept;
long cx_linux_fork() noexcept;
long cx_linux_exit_group(int status) noexcept;
long cx_linux_map_file(unsigned long size,int prot,int sharing,int fd,long offset) noexcept;
long cx_linux_unmap_file(void* data,unsigned long size) noexcept;
long cx_linux_sync_file(void* data,unsigned long size) noexcept;
long cx_linux_willneed(int fd,long offset,long length) noexcept;
long cx_linux_getrandom(void*,unsigned long,unsigned) noexcept;
long cx_linux_waitpid(int,int*,int) noexcept;
long cx_linux_kill(int,int) noexcept;
long cx_linux_gettid() noexcept;
long cx_linux_tgkill(int,int,int) noexcept;
long cx_linux_signal(int,cx::native::linux_io::handler_type,cx::native::linux_io::handler_type*) noexcept;
}

#if !defined(CX_NATIVE_LINUX_IO_PROVIDER)
#include <sys/types.h>
#include <cerrno>
#ifndef EWOULDBLOCK
#define EWOULDBLOCK EAGAIN
#endif

// Every operation has its own typed provider in the platform archive.
// The caller's TLS errno changes only on failure. Linux read/write,
// lock and close are single actions. EINTR policy belongs to the caller.
namespace cx::native::linux_io {
inline long result(long raw) noexcept {
    if(raw<0) {
        errno=cx_errno_from_os(-raw);
        return -1;
    }
    return raw;
}
}
#endif

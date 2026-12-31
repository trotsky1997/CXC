// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_io.hpp>
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
#define _SC_PAGESIZE 30
#define _SC_PAGE_SIZE _SC_PAGESIZE
#if defined(__CX_NATIVE_SYSTEM_ABI__)
#include <cx/native_linux_system.hpp>
#define _SC_NPROCESSORS_ONLN 84
extern "C" long cx_system_sysconf(int) noexcept asm("sysconf");
extern "C" pid_t gettid() noexcept;
inline long sysconf(int name) noexcept {
    // Linux's configured page size and online processor count have no
    // indeterminate (-1 without errno) result. Preserve errno on success.
    if(name!=_SC_PAGESIZE && name!=_SC_NPROCESSORS_ONLN){errno=EINVAL;return -1;}
    const long value=cx_system_sysconf(name);
    return value==-1?cx::native::linux_system::failed():value;
}
#else
// Linux x86-64 uses a 4 KiB base page, including on huge-page systems.
extern "C" inline long sysconf(int name) noexcept {
    if(name==_SC_PAGESIZE)return 4096;
    errno=EINVAL;return -1;
}
#endif
#if defined(__CX_NATIVE_SYSTEM_ABI__)
// Let the system runtime prepare and restore its allocator state across
// fork. Report a failed call through the selected errno slot.
extern "C" pid_t cx_system_fork() noexcept asm("fork");
extern "C++" inline pid_t fork() noexcept {
    return cx::native::linux_system::result(cx_system_fork());
}
#else
extern "C" inline pid_t fork() noexcept {
    return cx::native::linux_io::result(cx_linux_fork());
}
#endif
extern "C" {
inline int setpgid(pid_t pid,pid_t group) noexcept {
    return cx::native::linux_io::result(cx_linux_setpgid(pid,group));
}
[[noreturn]] inline void _exit(int status) noexcept {
    (void)cx_linux_exit_group(status);
    __builtin_trap();
}
extern char** environ;
inline int execve(const char* path,char* const argv[],char* const envp[]) noexcept {
    return cx::native::linux_io::result(cx_linux_execve(path,argv,envp));
}
inline int execv(const char* path,char* const argv[]) noexcept {return execve(path,argv,environ);}
inline ssize_t read(int fd, void* buffer, size_t count) noexcept {
    return cx::native::linux_io::result(cx_linux_read(fd, buffer, count));
}
inline ssize_t write(int fd, const void* buffer, size_t count) noexcept {
    return cx::native::linux_io::result(cx_linux_write(fd, buffer, count));
}
inline ssize_t pread(int fd, void* buffer, size_t count, off_t position) noexcept {
    return cx::native::linux_io::result(cx_linux_pread(fd, buffer, count, position));
}
inline int close(int fd) noexcept {
    return cx::native::linux_io::result(cx_linux_close(fd));
}
inline off_t lseek(int fd, off_t offset, int origin) noexcept {
    return cx::native::linux_io::result(cx_linux_lseek(fd, offset, origin));
}
inline int fsync(int fd) noexcept {
    return cx::native::linux_io::result(cx_linux_fsync(fd));
}
inline int ftruncate(int fd, off_t size) noexcept {
    return cx::native::linux_io::result(cx_linux_ftruncate(fd, size));
}
inline int access(const char* path, int mode) noexcept {
    return cx::native::linux_io::result(cx_linux_access(path, mode));
}
inline char* getcwd(char* path, size_t capacity) noexcept {
    return cx::native::linux_io::result(cx_linux_getcwd(path, capacity))<0 ? nullptr : path;
}
inline int chdir(const char* path) noexcept {
    return cx::native::linux_io::result(cx_linux_chdir(path));
}
inline int unlink(const char* path) noexcept {
    return cx::native::linux_io::result(cx_linux_unlink(path));
}
inline ssize_t readlink(const char* path, char* buffer, size_t count) noexcept {
    return cx::native::linux_io::result(cx_linux_readlink(path, buffer, count));
}
inline int pipe2(int* fds, int flags) noexcept {
    return cx::native::linux_io::result(cx_linux_pipe2(fds, flags));
}
inline int pipe(int* fds) noexcept {return pipe2(fds,0);}
inline int dup2(int input, int output) noexcept {
    return cx::native::linux_io::result(cx_linux_dup2(input, output));
}
inline int isatty(int fd) noexcept {
    return cx::native::linux_io::result(cx_linux_isatty(fd))==0;
}
inline pid_t getpid() noexcept {
    return static_cast<pid_t>(cx_linux_getpid());
}
inline pid_t getppid() noexcept {
    return static_cast<pid_t>(cx_linux_getppid());
}
inline uid_t getuid() noexcept {
    return static_cast<uid_t>(cx_linux_getuid());
}
inline uid_t geteuid() noexcept {
    return static_cast<uid_t>(cx_linux_geteuid());
}
inline gid_t getgid() noexcept {
    return static_cast<gid_t>(cx_linux_getgid());
}
inline gid_t getegid() noexcept {
    return static_cast<gid_t>(cx_linux_getegid());
}
}

#if defined(__CX_NATIVE_SYSTEM_ABI__)
// Preserve the caller's explicit executable path and NUL-terminated
// argument list. execv reports failures through the selected errno slot.
template<class... Args>
inline int execl(const char* path,const char* first,Args... rest) noexcept {
    char* arguments[]={const_cast<char*>(first),const_cast<char*>(static_cast<const char*>(rest))...};
    if(arguments[sizeof...(Args)]){errno=EINVAL;return -1;}
    return ::execv(path,arguments);
}
extern "C" int cx_system_unlinkat(int,const char*,int) noexcept asm("unlinkat");
inline int unlinkat(int dir,const char* leaf,int flags) noexcept {
    return cx::native::linux_system::result(cx_system_unlinkat(dir,leaf,flags));
}
using useconds_t=unsigned;
extern "C" int cx_system_usleep(useconds_t) asm("usleep");
inline int usleep(useconds_t usecs) {
    return cx::native::linux_system::result(cx_system_usleep(usecs));
}
#endif

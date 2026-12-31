// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <sys/stat.h>
#define AT_FDCWD (-100)
#define AT_SYMLINK_NOFOLLOW 0x100
#define AT_REMOVEDIR 0x200
#define AT_EMPTY_PATH 0x1000
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_ACCMODE 3
#define O_CREAT 0100
#define O_EXCL 0200
#define O_TRUNC 01000
#define O_APPEND 02000
#define O_NONBLOCK 04000
#define O_DIRECTORY 0200000
#define O_NOFOLLOW 0400000
#define O_CLOEXEC 02000000
#define O_PATH 010000000
#define F_DUPFD 0
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define F_DUPFD_CLOEXEC 1030
#define FD_CLOEXEC 1

extern "C" {
inline int openat(int dir,const char* path,int flags,...) noexcept {
    mode_t mode=0;
    if(flags&O_CREAT) {
        __builtin_va_list args;
        __builtin_va_start(args,flags);
        mode=__builtin_va_arg(args,mode_t);
        __builtin_va_end(args);
    }
    return cx::native::linux_io::result(cx_linux_openat(dir,path,flags,mode));
}
inline int open(const char* path,int flags,...) noexcept {
    mode_t mode=0;
    if(flags&O_CREAT) {
        __builtin_va_list args;
        __builtin_va_start(args,flags);
        mode=__builtin_va_arg(args,mode_t);
        __builtin_va_end(args);
    }
    return cx::native::linux_io::result(cx_linux_openat(AT_FDCWD,path,flags,mode));
}
inline int fcntl(int fd,int command,...) noexcept {
    int value=0;
    if(command==F_DUPFD || command==F_DUPFD_CLOEXEC || command==F_SETFD || command==F_SETFL) {
        __builtin_va_list args;
        __builtin_va_start(args,command);
        value=__builtin_va_arg(args,int);
        __builtin_va_end(args);
    } else if(command!=F_GETFD && command!=F_GETFL) {
        errno=EINVAL;
        return -1;
    }
    return cx::native::linux_io::result(cx_linux_fcntl(fd,command,value));
}
}
#define POSIX_FADV_WILLNEED 3
extern "C" inline int posix_fadvise(int fd,off_t offset,off_t length,int advice) noexcept {
    // POSIX returns an error value directly, without changing errno.
    if(advice!=POSIX_FADV_WILLNEED)return EINVAL;
    const long status=cx_linux_willneed(fd,offset,length);
    return status<0?cx_errno_from_os(-status):0;
}

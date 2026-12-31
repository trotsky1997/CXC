// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_io.hpp>

// Native Linux x86-64 stat, including signed nanosecond-resolution times.
struct timespec { time_t tv_sec; long tv_nsec; };
struct stat {
    dev_t st_dev;
    ino_t st_ino;
    nlink_t st_nlink;
    mode_t st_mode;
    uid_t st_uid;
    gid_t st_gid;
    int __pad0;
    dev_t st_rdev;
    off_t st_size;
    blksize_t st_blksize;
    blkcnt_t st_blocks;
    timespec st_atim;
    timespec st_mtim;
    timespec st_ctim;
    long __reserved[3];
};
static_assert(sizeof(struct stat)==144 && alignof(struct stat)==8 &&
              __builtin_offsetof(struct stat,st_mode)==24 &&
              __builtin_offsetof(struct stat,st_size)==48 &&
              __builtin_offsetof(struct stat,st_mtim)==88 &&
              __builtin_offsetof(struct stat,st_ctim)==104);
#define S_IFMT 0170000
#define S_IFIFO 0010000
#define S_IFCHR 0020000
#define S_IFDIR 0040000
#define S_IFBLK 0060000
#define S_IFREG 0100000
#define S_IFLNK 0120000
#define S_IFSOCK 0140000
#define S_ISREG(m) (((m)&S_IFMT)==S_IFREG)
#define S_ISDIR(m) (((m)&S_IFMT)==S_IFDIR)
#define S_ISLNK(m) (((m)&S_IFMT)==S_IFLNK)
#define S_ISFIFO(m) (((m)&S_IFMT)==S_IFIFO)
#define S_ISCHR(m) (((m)&S_IFMT)==S_IFCHR)
#define S_ISBLK(m) (((m)&S_IFMT)==S_IFBLK)
#define S_ISSOCK(m) (((m)&S_IFMT)==S_IFSOCK)
#define S_IRWXU 0700
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IXUSR 0100
#define S_IRWXG 0070
#define S_IRGRP 0040
#define S_IWGRP 0020
#define S_IXGRP 0010
#define S_IRWXO 0007
#define S_IROTH 0004
#define S_IWOTH 0002
#define S_IXOTH 0001

extern "C" {
inline int fstat(int fd,struct stat* info) noexcept {
    return cx::native::linux_io::result(cx_linux_fstat(fd,info));
}
inline int fstatat(int dir,const char* path,struct stat* info,int flags) noexcept {
    return cx::native::linux_io::result(cx_linux_fstatat(dir,path,info,flags));
}
inline int stat(const char* path,struct stat* info) noexcept {return fstatat(-100,path,info,0);}
inline int lstat(const char* path,struct stat* info) noexcept {return fstatat(-100,path,info,0x100);}
inline int chmod(const char* path,mode_t mode) noexcept {
    return cx::native::linux_io::result(cx_linux_chmod(path,mode));
}
inline int fchmod(int fd,mode_t mode) noexcept {
    return cx::native::linux_io::result(cx_linux_fchmod(fd,mode));
}
}

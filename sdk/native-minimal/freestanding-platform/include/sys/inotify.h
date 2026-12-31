// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <fcntl.h>
#define IN_NONBLOCK O_NONBLOCK
#define IN_CLOEXEC O_CLOEXEC
#define IN_ATTRIB 0x00000004u
#define IN_CLOSE_WRITE 0x00000008u
#define IN_MOVED_FROM 0x00000040u
#define IN_MOVED_TO 0x00000080u
#define IN_CREATE 0x00000100u
#define IN_DELETE 0x00000200u
#define IN_DELETE_SELF 0x00000400u
#define IN_MOVE_SELF 0x00000800u
#define IN_Q_OVERFLOW 0x00004000u
#define IN_IGNORED 0x00008000u
#define IN_ONLYDIR 0x01000000u
#define IN_DONT_FOLLOW 0x02000000u
#define IN_ISDIR 0x40000000u
struct inotify_event {
    int wd;
    unsigned mask,cookie,len;
    char name[];
};
static_assert(sizeof(inotify_event)==16 && __builtin_offsetof(inotify_event,name)==16);
extern "C" {
inline int inotify_init1(int flags) noexcept {
    return cx::native::linux_io::result(cx_linux_inotify_init1(flags));
}
inline int inotify_add_watch(int fd,const char* path,unsigned mask) noexcept {
    return cx::native::linux_io::result(cx_linux_inotify_add_watch(fd,path,mask));
}
}

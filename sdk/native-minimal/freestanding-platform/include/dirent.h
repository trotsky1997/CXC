// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>

#define DT_UNKNOWN 0
#define DT_FIFO 1
#define DT_CHR 2
#define DT_DIR 4
#define DT_BLK 6
#define DT_REG 8
#define DT_LNK 10
#define DT_SOCK 12
struct dirent {
    ino_t d_ino;
    off_t d_off;
    unsigned short d_reclen;
    unsigned char d_type;
    char d_name[256];
};
static_assert(__builtin_offsetof(struct dirent,d_name)==19 && sizeof(dirent)==280);
struct DIR {
    int fd;
    unsigned at,used;
    struct dirent entry;
    alignas(8) unsigned char data[8192];
};
extern "C" {
inline DIR* opendir(const char* name) noexcept {
    const int fd=::open(name,O_RDONLY|O_DIRECTORY|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return nullptr;
    auto* d=static_cast<DIR*>(std::malloc(sizeof(DIR)));
    if(!d){::close(fd);errno=ENOMEM;return nullptr;}
    d->fd=fd;d->at=0;d->used=0;
    return d;
}
inline int dirfd(DIR* d) noexcept {return d->fd;}
inline int closedir(DIR* d) noexcept {
    const int fd=d->fd;
    std::free(d);
    return ::close(fd);
}
inline struct dirent* readdir(DIR* d) noexcept {
    // The record returned to the caller lives until the next read. Keep
    // the kernel buffer separate so no fixed-size access crosses its end.
    for(;;) {
        if(d->at==d->used) {
            const long n=cx_linux_getdents64(d->fd,d->data,sizeof(d->data));
            if(!n || n==-ENOENT)return nullptr;
            if(n<0){errno=cx_errno_from_os(-n);return nullptr;}
            if(static_cast<unsigned long>(n)>sizeof(d->data)){errno=EIO;return nullptr;}
            d->at=0;d->used=static_cast<unsigned>(n);
        }
        const auto* record=d->data+d->at;
        const unsigned remaining=d->used-d->at;
        if(remaining<24){errno=EIO;return nullptr;}
        const unsigned count=record[16]+256u*record[17];
        if(count<24 || count>remaining || count%8){errno=EIO;return nullptr;}
        d->at+=count;
        unsigned length=0;
        while(length<count-19 && record[19+length] && record[19+length]!='/')++length;
        if(!length || length==count-19 || record[19+length]){errno=EIO;return nullptr;}
        if(length>=sizeof(d->entry.d_name)){errno=EOVERFLOW;return nullptr;}
        auto* bytes=reinterpret_cast<unsigned char*>(&d->entry);
        for(unsigned i=0;i<20+length;++i)bytes[i]=record[i];
        if(d->entry.d_ino)return &d->entry;
    }
}
}

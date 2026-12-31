// SPDX-License-Identifier: Apache-2.0
#pragma once
// Private shared Linux x64 selected Native pinned-executable boundary.
// Extracted from the actual leaf-only system run_task provider: no shell,
// PATH lookup, script, set-id image or arbitrary raw syscall export.
#include "kernel.hpp"
namespace cxc_native_exec {
struct KernelStat {
    unsigned long dev,ino,links;unsigned mode,uid,gid,pad;
    unsigned long special;long size,block_size,blocks;
    unsigned long at,an,mt,mn,ct,cn;long reserved[3];
};
static_assert(sizeof(KernelStat)==144 && alignof(KernelStat)==8 &&
              __builtin_offsetof(KernelStat,mode)==24);

// Shared descriptor admission and exact ELF64 x86-64 prefix only. The
// caller still chooses its own executable-kind rule; interpreter remains
// precisely ET_EXEC as before.
static inline long open_pinned_header(int directory,const char* path,KernelStat& status,unsigned char* elf) noexcept {
    constexpr long flags=0400000|02000000|04000; // NOFOLLOW,CLOEXEC,NONBLOCK
    const long file=kernel(257,directory,reinterpret_cast<long>(path),flags,0);
    if(file<0)return file;
    long r=kernel(5,file,reinterpret_cast<long>(&status));
    if(r<0||(status.mode&0170000)!=0100000||!(status.mode&0111)||(status.mode&06000)||file<3) {
        (void)kernel(3,file);return r<0?r:-22;
    }
    r=kernel(17,file,reinterpret_cast<long>(elf),64,0);
    if(r!=64||elf[0]!=127||elf[1]!='E'||elf[2]!='L'||elf[3]!='F'||elf[4]!=2||elf[5]!=1||
       elf[18]!=62||elf[19]!=0) {
        (void)kernel(3,file);return r<0?r:-8;
    }
    return file;
}
static inline long open_pinned(int directory,const char* path) noexcept {
    KernelStat status;unsigned char elf[64];
    const long file=open_pinned_header(directory,path,status,elf);
    if(file<0)return file;
    if(elf[16]!=2||elf[17]!=0){(void)kernel(3,file);return -8;}
    return file;
}
static inline long execute_pinned(long file,const char* const* argv,const char* const* envp) noexcept {
    return kernel(322,file,reinterpret_cast<long>(""),reinterpret_cast<long>(argv),
                  reinterpret_cast<long>(envp),0x1000);
}
}
